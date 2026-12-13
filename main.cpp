#include <algorithm>
#include <cerrno>
#include <charconv>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <sys/file.h>
#include <system_error>
#include <unistd.h>
#include <vector>

namespace student_projects {

enum class Status { todo, doing, done };

Status parse_status(const std::string& value);
const char* status_name(Status status);

class Task {
public:
    Task(int id, const std::string& title, const std::string& member);

    int id() const;
    const std::string& title() const;
    const std::string& member() const;
    Status status() const;
    void change_status(Status next);

private:
    int id_;
    std::string title_;
    std::string member_;
    Status status_ = Status::todo;
};

class Project {
public:
    Project(int id, const std::string& name);

    int id() const;
    const std::string& name() const;
    const std::vector<std::string>& members() const;
    const std::vector<Task>& tasks() const;
    std::size_t done_count() const;

    void add_member(const std::string& member);
    int add_task(const std::string& title, const std::string& member);
    void change_status(int task_id, Status next);

private:
    int id_;
    std::string name_;
    std::vector<std::string> members_;
    std::vector<Task> tasks_;
};

class Registry {
public:
    int add_project(const std::string& name);
    Project& project(int id);
    const Project& project(int id) const;
    const std::vector<Project>& projects() const;

private:
    std::vector<Project> projects_;
};

//Сортировка проектов по имени или прогрессу 
class ProjectOrder {
public:
    virtual ~ProjectOrder() = default;
    virtual bool before(const Project& left, const Project& right) const = 0;
};

class NameOrder final : public ProjectOrder {
public:
    bool before(const Project& left, const Project& right) const override;
};

class ProgressOrder final : public ProjectOrder {
public:
    bool before(const Project& left, const Project& right) const override;
};

std::vector<const Project*> ordered_projects(const Registry& registry,
                                             const ProjectOrder& order);

//Блокируем файл на время команды: пока читаем, меняем и сохраняем данные
class ProjectFile {
public:
    explicit ProjectFile(const std::filesystem::path& path);
    ~ProjectFile();

    ProjectFile(const ProjectFile&) = delete;
    ProjectFile& operator=(const ProjectFile&) = delete;

    Registry load() const;
    void save(const Registry& registry) const;

private:
    std::filesystem::path path_;
    int lock_;
};

namespace {

void check_text(const std::string& text) {
    if (text.find_first_not_of(" \t\r\n") == std::string::npos ||
        text.find_first_of("\r\n") != std::string::npos ||
        text.find('\0') != std::string::npos) {
        throw std::invalid_argument("Expected non-empty text on one line");
    }
}

int next_id(std::size_t size) {
    if (size >= static_cast<std::size_t>(std::numeric_limits<int>::max())) {
        throw std::overflow_error("No more IDs available");
    }
    return static_cast<int>(size) + 1;
}

std::size_t checked_index(int id, std::size_t size, const char* message) {
    if (id <= 0 || static_cast<std::size_t>(id) > size) {
        throw std::out_of_range(message);
    }
    return static_cast<std::size_t>(id - 1);
}

}

Status parse_status(const std::string& value) {
    if (value == "todo") {
        return Status::todo;
    }
    if (value == "doing") {
        return Status::doing;
    }
    if (value == "done") {
        return Status::done;
    }
    throw std::invalid_argument("Expected status todo, doing or done");
}

const char* status_name(Status status) {
    switch (status) {
    case Status::todo:
        return "todo";
    case Status::doing:
        return "doing";
    case Status::done:
        return "done";
    }
    throw std::invalid_argument("Unknown task status");
}

Task::Task(int id, const std::string& title, const std::string& member)
    : id_(id), title_(title), member_(member) {
    check_text(title);
    check_text(member);
}

int Task::id() const { return id_; }
const std::string& Task::title() const { return title_; }
const std::string& Task::member() const { return member_; }
Status Task::status() const { return status_; }

void Task::change_status(Status next) {
    if (next == status_) {
        return;
    }
    if ((status_ == Status::todo && next == Status::doing) ||
        (status_ == Status::doing && next == Status::done)) {
        status_ = next;
        return;
    }
    throw std::invalid_argument("Allowed status transitions: todo -> doing -> done");
}

Project::Project(int id, const std::string& name) : id_(id), name_(name) {
    check_text(name);
}

int Project::id() const { return id_; }
const std::string& Project::name() const { return name_; }
const std::vector<std::string>& Project::members() const { return members_; }
const std::vector<Task>& Project::tasks() const { return tasks_; }

std::size_t Project::done_count() const {
    return static_cast<std::size_t>(
        std::count_if(tasks_.begin(), tasks_.end(), [](const Task& task) {
            return task.status() == Status::done;
        }));
}

void Project::add_member(const std::string& member) {
    check_text(member);
    if (std::find(members_.begin(), members_.end(), member) != members_.end()) {
        throw std::invalid_argument("Member already belongs to this project");
    }
    members_.push_back(member);
}

int Project::add_task(const std::string& title, const std::string& member) {
    if (std::find(members_.begin(), members_.end(), member) == members_.end()) {
        throw std::invalid_argument("Task member must belong to this project");
    }
    const int id = next_id(tasks_.size());
    tasks_.emplace_back(id, title, member);
    return id;
}

void Project::change_status(int task_id, Status next) {
    tasks_[checked_index(task_id, tasks_.size(), "Task not found")].change_status(next);
}

int Registry::add_project(const std::string& name) {
    const int id = next_id(projects_.size());
    projects_.emplace_back(id, name);
    return id;
}

Project& Registry::project(int id) {
    return projects_[checked_index(id, projects_.size(), "Project not found")];
}

const Project& Registry::project(int id) const {
    return projects_[checked_index(id, projects_.size(), "Project not found")];
}

const std::vector<Project>& Registry::projects() const { return projects_; }

bool NameOrder::before(const Project& left, const Project& right) const {
    if (left.name() == right.name()) {
        return left.id() < right.id();
    }
    return left.name() < right.name();
}

bool ProgressOrder::before(const Project& left, const Project& right) const {
    const std::uint64_t left_total = std::max(std::size_t{1}, left.tasks().size());
    const std::uint64_t right_total = std::max(std::size_t{1}, right.tasks().size());
    //Сравниваю без округления, если задач нет, то равно нулю
    const std::uint64_t left_score = left.done_count() * right_total;
    const std::uint64_t right_score = right.done_count() * left_total;
    if (left_score == right_score) {
        return left.id() < right.id();
    }
    return left_score > right_score;
}

std::vector<const Project*> ordered_projects(const Registry& registry,
                                             const ProjectOrder& order) {
    std::vector<const Project*> result;
    result.reserve(registry.projects().size());
    for (const Project& project : registry.projects()) {
        result.push_back(&project);
    }
    std::sort(result.begin(), result.end(),
              [&order](const Project* left, const Project* right) {
                  return order.before(*left, *right);
              });
    return result;
}

namespace {

int lock_file(const std::filesystem::path& path) {
    const std::string name = path.string() + ".lock";
    const int fd = ::open(name.c_str(), O_CREAT | O_RDWR, 0600);
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), "Cannot open project lock");
    }
    int result = 0;
    do {
        result = ::flock(fd, LOCK_EX);
    } while (result == -1 && errno == EINTR);
    if (result == -1) {
        const int error = errno;
        ::close(fd);
        throw std::system_error(error, std::generic_category(), "Cannot lock project file");
    }
    return fd;
}

std::string read_text(std::istream& line) {
    std::string value;
    line >> std::ws;
    if (line.peek() != '"' || !(line >> std::quoted(value))) {
        throw std::runtime_error("Expected quoted field");
    }
    return value;
}

void read_record(Registry& registry, const std::string& record) {
    std::istringstream line(record);
    char type = '\0';
    if (!(line >> type)) {
        throw std::runtime_error("Missing record type");
    }
    int project_id = 0;
    if (!(line >> project_id)) {
        throw std::runtime_error("Missing project ID");
    }
    if (type == 'P') {
        if (registry.add_project(read_text(line)) != project_id) {
            throw std::runtime_error("Unexpected project ID");
        }
    } else if (type == 'M') {
        registry.project(project_id).add_member(read_text(line));
    } else if (type == 'T') {
        int task_id = 0;
        std::string raw_status;
        if (!(line >> task_id >> raw_status)) {
            throw std::runtime_error("Missing task ID or status");
        }
        const Status status = parse_status(raw_status);
        const std::string title = read_text(line);
        const std::string member = read_text(line);
        Project& project = registry.project(project_id);
        if (project.add_task(title, member) != task_id) {
            throw std::runtime_error("Unexpected task ID");
        }
        if (status != Status::todo) {
            project.change_status(task_id, Status::doing);
            project.change_status(task_id, status);
        }
    } else {
        throw std::runtime_error("Unknown record type");
    }
    line >> std::ws;
    if (!line.eof()) {
        throw std::runtime_error("Extra fields");
    }
}

void write_records(std::ostream& out, const Registry& registry) {
    out << "STUDENT_PROJECTS 1\n";
    for (const Project& project : registry.projects()) {
        out << "P " << project.id() << ' ' << std::quoted(project.name()) << '\n';
        for (const std::string& member : project.members()) {
            out << "M " << project.id() << ' ' << std::quoted(member) << '\n';
        }
        for (const Task& task : project.tasks()) {
            out << "T " << project.id() << ' ' << task.id() << ' '
                << status_name(task.status()) << ' ' << std::quoted(task.title())
                << ' ' << std::quoted(task.member()) << '\n';
        }
    }
}

}

ProjectFile::ProjectFile(const std::filesystem::path& path)
    : path_(std::filesystem::weakly_canonical(path)), lock_(lock_file(path_)) {}

ProjectFile::~ProjectFile() {
    ::close(lock_);
}

Registry ProjectFile::load() const {
    Registry registry;
    if (!std::filesystem::exists(path_)) {
        return registry;
    }
    if (!std::filesystem::is_regular_file(path_)) {
        throw std::runtime_error("Project path is not a regular file");
    }
    std::ifstream in(path_);
    if (!in) {
        throw std::runtime_error("Cannot open project file");
    }
    std::string record;
    if (!std::getline(in, record) || record != "STUDENT_PROJECTS 1") {
        throw std::runtime_error("Invalid project file header");
    }
    std::size_t line_number = 1;
    while (std::getline(in, record)) {
        ++line_number;
        try {
            read_record(registry, record);
        } catch (const std::exception& error) {
            throw std::runtime_error("Project file line " + std::to_string(line_number) +
                                     ": " + error.what());
        }
    }
    if (in.bad() || !in.eof()) {
        throw std::runtime_error("Cannot read project file");
    }
    return registry;
}

void ProjectFile::save(const Registry& registry) const {
    std::string temporary_name = path_.string() + ".tmp.XXXXXX";
    const int fd = ::mkstemp(temporary_name.data());
    if (fd < 0) {
        throw std::system_error(errno, std::generic_category(), "Cannot create temporary file");
    }
    ::close(fd);
    try {
        std::ofstream out(temporary_name);
        write_records(out, registry);
        out.close();
        if (!out) {
            throw std::runtime_error("Cannot write project file");
        }
        //Сначала записываем новый, потом заменяем старый
        std::filesystem::rename(temporary_name, path_);
    } catch (...) {
        std::error_code cleanup_error;
        std::filesystem::remove(temporary_name, cleanup_error);
        throw;
    }
}

namespace {

int parse_id(const std::string& text) {
    int value = 0;
    const char* const end = text.data() + text.size();
    const std::from_chars_result result = std::from_chars(text.data(), end, value);
    if (result.ec != std::errc{} || result.ptr != end || value <= 0) {
        throw std::invalid_argument("Expected a positive integer ID: " + text);
    }
    return value;
}

void print_help() {
    std::cout << "Usage: student-projects [--file PATH] COMMAND\n"
              << "  add-project NAME\n"
              << "  add-member PROJECT_ID NAME\n"
              << "  add-task PROJECT_ID TITLE MEMBER\n"
              << "  status PROJECT_ID TASK_ID todo|doing|done\n"
              << "  show PROJECT_ID\n"
              << "  list [name|progress]\n"
              << "  help\n";
}

void require_count(const std::vector<std::string>& args, std::size_t count) {
    if (args.size() != count) {
        throw std::invalid_argument("Wrong number of arguments for " + args.front());
    }
}

void print_project(const Project& project) {
    std::cout << "Project " << project.id() << ": " << project.name() << '\n';
    for (const std::string& member : project.members()) {
        std::cout << "Member: " << member << '\n';
    }
    for (const Task& task : project.tasks()) {
        std::cout << "Task " << task.id() << " [" << status_name(task.status()) << "] "
                  << task.title() << " | " << task.member() << '\n';
    }
    std::cout << "Progress: " << project.done_count() << '/' << project.tasks().size() << '\n';
}

void print_listing(const Registry& registry, const std::string& criterion) {
    const NameOrder by_name;
    const ProgressOrder by_progress;
    const ProjectOrder* order = &by_name;
    if (criterion == "progress") {
        order = &by_progress;
    } else if (criterion != "name") {
        throw std::invalid_argument("Expected list order name or progress");
    }
    if (registry.projects().empty()) {
        std::cout << "No projects\n";
        return;
    }
    for (const Project* project : ordered_projects(registry, *order)) {
        std::cout << project->id() << " | " << project->name() << " | "
                  << project->done_count() << '/' << project->tasks().size() << '\n';
    }
}

void run(const std::filesystem::path& path, const std::vector<std::string>& args) {
    const std::string& command = args.front();
    const ProjectFile file(path);
    Registry registry = file.load();
    if (command == "add-project") {
        require_count(args, 2);
        const int id = registry.add_project(args[1]);
        file.save(registry);
        std::cout << "Project added: " << id << '\n';
    } else if (command == "add-member") {
        require_count(args, 3);
        registry.project(parse_id(args[1])).add_member(args[2]);
        file.save(registry);
        std::cout << "Member added\n";
    } else if (command == "add-task") {
        require_count(args, 4);
        const int id = registry.project(parse_id(args[1])).add_task(args[2], args[3]);
        file.save(registry);
        std::cout << "Task added: " << id << '\n';
    } else if (command == "status") {
        require_count(args, 4);
        registry.project(parse_id(args[1])).change_status(parse_id(args[2]), parse_status(args[3]));
        file.save(registry);
        std::cout << "Status updated\n";
    } else if (command == "show") {
        require_count(args, 2);
        const Registry& view = registry;
        print_project(view.project(parse_id(args[1])));
    } else if (command == "list") {
        if (args.size() > 2) {
            throw std::invalid_argument("Too many arguments for list");
        }
        print_listing(registry, args.size() == 2 ? args[1] : "name");
    } else {
        throw std::invalid_argument("Unknown command: " + command);
    }
}

}
}

int main(int argc, char* argv[]) {
    try {
        std::filesystem::path path = "projects.db";
        int first = 1;
        if (argc > 1 && std::string(argv[1]) == "--file") {
            if (argc < 4 || std::string(argv[2]).empty()) {
                throw std::invalid_argument("--file requires a path and a command");
            }
            path = argv[2];
            first = 3;
        }
        const std::vector<std::string> args(argv + first, argv + argc);
        if (args.empty() ||
            (args.size() == 1 && (args.front() == "help" || args.front() == "--help"))) {
            student_projects::print_help();
            return 0;
        }
        student_projects::run(path, args);
        return 0;
    } catch (const std::exception& error) {
        std::cerr << "Error: " << error.what() << '\n';
        return 1;
    }
}
