#include "student_projects.hpp"

#include <cassert>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>

using namespace student_projects;

template <typename Func>
void assert_throws(Func&& fn, const std::string& test_name) {
    bool thrown = false;
    try {
        fn();
    } catch (const std::exception&) {
        thrown = true;
    }
    if (!thrown) {
        std::cerr << "FAILED: Expected exception in " << test_name << '\n';
        std::abort();
    }
}

void test_tasks_and_statuses() {
    Project p(1, "OOP Coursework");
    assert(p.id() == 1);
    assert(p.name() == "OOP Coursework");

    p.add_member("Semyon");
    assert(p.members().size() == 1);

    // Дубликат участника должен вызывать исключение
    assert_throws([&]() { p.add_member("Semyon"); }, "duplicate member");

    // Нельзя назначить задачу человеку не из проекта
    assert_throws([&]() { p.add_task("Task 1", "Unknown"); }, "unknown member task");

    int t1 = p.add_task("Design classes", "Semyon");
    assert(t1 == 1);
    assert(p.tasks().size() == 1);
    assert(p.tasks()[0].status() == Status::todo);
    assert(p.done_count() == 0);

    // Запрещённый прыжок todo -> done
    assert_throws([&]() { p.change_status(t1, Status::done); }, "todo -> done jump");

    // Правильный цикл todo -> doing -> done
    p.change_status(t1, Status::doing);
    assert(p.tasks()[0].status() == Status::doing);

    p.change_status(t1, Status::done);
    assert(p.tasks()[0].status() == Status::done);
    assert(p.done_count() == 1);

    // Нельзя откатить done -> doing
    assert_throws([&]() { p.change_status(t1, Status::doing); }, "done -> doing rollback");
}

void test_sorting() {
    Registry reg;
    int id1 = reg.add_project("Beta Project");
    int id2 = reg.add_project("Alpha Project");

    // Beta: 1/1 задач выполнено (100%)
    reg.project(id1).add_member("Alice");
    int t1 = reg.project(id1).add_task("T1", "Alice");
    reg.project(id1).change_status(t1, Status::doing);
    reg.project(id1).change_status(t1, Status::done);

    // Alpha: 1/2 задач выполнено (50%)
    reg.project(id2).add_member("Bob");
    int t2 = reg.project(id2).add_task("T1", "Bob");
    reg.project(id2).add_task("T2", "Bob");
    reg.project(id2).change_status(t2, Status::doing);
    reg.project(id2).change_status(t2, Status::done);

    NameOrder by_name;
    auto name_sorted = ordered_projects(reg, by_name);
    assert(name_sorted.size() == 2);
    assert(name_sorted[0]->name() == "Alpha Project");
    assert(name_sorted[1]->name() == "Beta Project");

    ProgressOrder by_progress;
    auto progress_sorted = ordered_projects(reg, by_progress);
    assert(progress_sorted[0]->name() == "Beta Project");
    assert(progress_sorted[1]->name() == "Alpha Project");
}

void test_file_persistence() {
    const std::filesystem::path temp_db = "test_projects.db";
    const std::filesystem::path temp_lock = "test_projects.db.lock";
    std::filesystem::remove(temp_db);
    std::filesystem::remove(temp_lock);

    {
        ProjectFile pf(temp_db);
        Registry reg;
        int pid = reg.add_project("Persisted Project");
        reg.project(pid).add_member("Ivan");
        int tid = reg.project(pid).add_task("Write tests", "Ivan");
        reg.project(pid).change_status(tid, Status::doing);
        pf.save(reg);
    }

    {
        ProjectFile pf(temp_db);
        Registry loaded = pf.load();
        assert(loaded.projects().size() == 1);
        assert(loaded.project(1).name() == "Persisted Project");
        assert(loaded.project(1).members().size() == 1);
        assert(loaded.project(1).tasks().size() == 1);
        assert(loaded.project(1).tasks()[0].status() == Status::doing);
    }

    // Проверка реакции на битый файл
    {
        std::ofstream bad(temp_db);
        bad << "WRONG_HEADER\n";
    }
    assert_throws([&]() {
        ProjectFile pf(temp_db);
        pf.load();
    }, "corrupted header");

    std::filesystem::remove(temp_db);
    std::filesystem::remove(temp_lock);
}

void test_cli_commands() {
    const std::filesystem::path cli_db = "test_cli.db";
    const std::filesystem::path cli_lock = "test_cli.db.lock";
    std::filesystem::remove(cli_db);
    std::filesystem::remove(cli_lock);

    run(cli_db, {"add-project", "CLI Test"});
    run(cli_db, {"add-member", "1", "User1"});
    run(cli_db, {"add-task", "1", "TaskA", "User1"});
    run(cli_db, {"status", "1", "1", "doing"});
    run(cli_db, {"status", "1", "1", "done"});

    ProjectFile pf(cli_db);
    Registry reg = pf.load();
    assert(reg.project(1).done_count() == 1);

    std::filesystem::remove(cli_db);
    std::filesystem::remove(cli_lock);
}

int main() {
    test_tasks_and_statuses();
    test_sorting();
    test_file_persistence();
    test_cli_commands();

    std::cout << "All unit and integration tests passed successfully!\n";
    return 0;
}
