// AI programs use the window through the same small program as in real use.
#include "assistant_connection.hpp"
#include "instructor/assistant/bridge.hpp"
#include "instructor/core/project_file.hpp"
#include "main_window.hpp"
#include "test_files.hpp"

#include <httplib.h>

#include <QAction>
#include <QDialog>
#include <QImage>
#include <QLabel>
#include <QListWidget>
#include <QPushButton>
#include <QTest>
#include <QThread>
#include <QtConcurrentRun>

#include <fstream>
#include <memory>
#include <thread>

namespace {

using instructor::core::Project;
using instructor::desktop::MainWindow;
using instructor::test::Box;
using instructor::test::TestFolder;
using nlohmann::json;

/// Author with a connection of its own
class Assistant : public ::testing::Test {
protected:
    Assistant() {
        qputenv("INSTRUCTOR_CONNECTION_FILE", QByteArray::fromStdString((folder / "assistant.json").string()));
        window = std::make_unique<MainWindow>();
        EXPECT_EQ(window->StartAssistant(), QString());
    }
    ~Assistant() override {
        window.reset();
        qunsetenv("INSTRUCTOR_CONNECTION_FILE");
    }

    static Project TwoParts() {
        Project project;
        project.title = "Stand";
        project.model.name = "Stand";
        project.model.roots = {{"", "Plate", Box(50, 50, 5), std::nullopt, {}}, {"", "Post", Box(5, 5, 30, {20, 20, 5}), std::nullopt, {}}};
        AssignIdsFromNames(project.model);
        return project;
    }

    /// Waits for the answer while the window goes on.
    [[nodiscard]] json Call(const std::string& tool, const json& arguments = json::object()) const {
        const json message{{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"}, {"params", {{"name", tool}, {"arguments", arguments}}}};
        auto answer = QtConcurrent::run([file = folder / "assistant.json", text = message.dump()] { return instructor::assistant::Bridge(file).Answer(text); });
        EXPECT_TRUE(QTest::qWaitFor([&answer] { return answer.isFinished(); }, 30000)) << tool;
        return json::parse(answer.result())["result"];
    }
    static std::string TextOf(const json& answer) { return answer["content"].back().value("text", std::string()); }

    TestFolder folder;
    std::unique_ptr<MainWindow> window;
};

TEST_F(Assistant, DraftsStepsThatThePersonCanTakeBack) {
    EXPECT_NE(TextOf(Call("list_parts")).find("No model is open"), std::string::npos);
    window->ShowProject(TwoParts(), {});
    EXPECT_NE(TextOf(Call("list_parts")).find("\"Post\""), std::string::npos);
    const auto added = Call("add_steps", {{"steps", {{{"title", "Plate"}, {"text", "Lay it down."}, {"parts", {"Plate"}}, {"tools", {{{"name", "Hex key"}, {"setting", "5 mm"}}}}},
                                                     {{"title", "Post"}, {"parts", {"Post"}}}}}});
    EXPECT_EQ(added["isError"], false) << TextOf(added);
    ASSERT_EQ(window->Project().steps.size(), 2U);
    EXPECT_EQ(window->Project().media.size(), 1U); // The picture of the hex key
    EXPECT_TRUE(window->isWindowModified());
    const auto id = window->Project().steps[0].id;
    EXPECT_EQ(Call("remove_steps", {{"steps", {id}}})["isError"], false);
    EXPECT_EQ(window->Project().media.size(), 0U);
    EXPECT_EQ(Call("take_back")["isError"], false);
    ASSERT_EQ(window->Project().steps.size(), 2U);
    EXPECT_EQ(window->Project().steps[0].id, id);
    EXPECT_EQ(window->Project().media.size(), 1U);
    EXPECT_EQ(Call("set_title", {{"title", "Lamp stand"}})["isError"], false);
    EXPECT_TRUE(window->windowTitle().startsWith(QStringLiteral("Lamp stand")));
    EXPECT_EQ(window->TakeBackAssistant(), QString());
    EXPECT_EQ(window->Project().title, "Stand");
    EXPECT_EQ(window->TakeBackAssistant(), QString());
    EXPECT_TRUE(window->Project().steps.empty());
    EXPECT_NE(window->TakeBackAssistant(), QString());
}

TEST_F(Assistant, MarksFixtures) {
    window->ShowProject(TwoParts(), {});
    ASSERT_EQ(Call("add_steps", {{"steps", {{{"title", "Both"}, {"parts", {"Plate", "Post"}}}}}})["isError"], false);
    EXPECT_EQ(Call("mark_fixtures", {{"parts", {"Pump"}}})["isError"], true);
    EXPECT_EQ(Call("mark_fixtures", {{"parts", {"Plate"}}})["isError"], false);
    EXPECT_EQ(window->Project().steps[0].parts, std::vector<std::string>{"Post"});
    EXPECT_EQ(Call("take_back")["isError"], true);
    EXPECT_EQ(Call("mark_fixtures", {{"parts", {"Plate"}}, {"are_fixtures", false}})["isError"], false);
    EXPECT_TRUE(window->Project().model.fixtures.empty());
}

TEST_F(Assistant, SeesPictures) {
    window->ShowProject(TwoParts(), {});
    ASSERT_EQ(Call("add_steps", {{"steps", {{{"title", "Plate"}, {"parts", {"Plate"}}}, {{"title", "Post"}, {"parts", {"Post"}}}}}})["isError"], false);
    const auto step = window->Project().steps[0].id;
    const auto picture = [this](const json& arguments) {
        const auto answer = Call("look", arguments);
        EXPECT_EQ(answer["isError"], false) << TextOf(answer);
        const auto bytes = QByteArray::fromBase64(QByteArray::fromStdString(answer["content"][0].value("data", std::string())));
        const auto image = QImage::fromData(bytes, "JPEG");
        EXPECT_EQ(image.size(), QSize(1024, 768));
        return image;
    };
    const auto whole = picture(json::object());
    EXPECT_NE(whole, picture({{"step", step}})); // Without the post
    EXPECT_NE(whole, picture({{"view", "front"}}));
    EXPECT_NE(whole, picture({{"highlight", {"Post"}}}));
    EXPECT_NE(whole, picture({{"highlight", {"Post"}}, {"close_up", true}}));
    EXPECT_NE(whole, picture({{"explode", 1}}));
    EXPECT_EQ(whole, picture(json::object())); // Nothing of the other pictures is left.
    EXPECT_EQ(Call("look", {{"parts", {"Pump"}}})["isError"], true);
}

TEST_F(Assistant, OpensAndSavesFiles) {
    const auto file = (folder / "stand.winst").string();
    ASSERT_TRUE(SaveProject(TwoParts(), file));
    const auto opened = Call("open_model", {{"file", file}});
    EXPECT_EQ(opened["isError"], false) << TextOf(opened);
    EXPECT_EQ(window->Project().title, "Stand");
    ASSERT_EQ(Call("set_title", {{"title", "New"}})["isError"], false);
    EXPECT_NE(TextOf(Call("open_model", {{"file", file}})).find("not saved"), std::string::npos);
    EXPECT_EQ(Call("save_instruction")["isError"], false);
    EXPECT_EQ(instructor::core::LoadProject(file).value.title, "New");

    const auto other = (folder / "other.winst").string();
    EXPECT_EQ(Call("save_instruction", {{"file", other}})["isError"], false);
    EXPECT_EQ(Call("save_instruction", {{"file", file}})["isError"], true); // It exists.
    EXPECT_EQ(Call("save_instruction", {{"file", file}, {"replace", true}})["isError"], false);
    EXPECT_EQ(Call("save_instruction", {{"file", (folder / "run.bat").string()}})["isError"], true);
    EXPECT_EQ(Call("open_model", {{"file", "//server/share/a.step"}})["isError"], true);
    EXPECT_EQ(Call("open_model", {{"file", (folder / "gone.step").string()}})["isError"], true);
    std::ofstream(folder / "bad.step") << "nonsense";
    int told = 0;
    QObject::connect(window.get(), &MainWindow::opened, window.get(), [&told] { ++told; });
    EXPECT_EQ(Call("open_model", {{"file", (folder / "bad.step").string()}})["isError"], true);
    EXPECT_EQ(told, 0); // Author would show a box that nobody asked for.
}

TEST_F(Assistant, FetchesTheModelFromSpark3D) {
    const auto file = folder / "stand.winst";
    ASSERT_TRUE(SaveProject(TwoParts(), file));
    // Stands in for Spark3D. It has no code to ask for.
    httplib::Server spark;
    spark.Post("/mcp", [&file](const httplib::Request& request, httplib::Response& response) {
        EXPECT_EQ(json::parse(request.body)["params"]["name"], "list_documents");
        const json documents{{"documents", {{{"name", "Stand"}, {"file", file.string()}, {"kind", "assembly"}, {"unsaved_changes", false}, {"shown", true}}}}};
        response.set_content(json{{"jsonrpc", "2.0"}, {"id", 1}, {"result", {{"content", {{{"type", "text"}, {"text", documents.dump()}}}}}}}.dump(), "application/json");
    });
    const int port = spark.bind_to_any_port("127.0.0.1");
    std::thread thread([&spark] { spark.listen_after_bind(); });
#ifdef _WIN32
    const char* variable = "LOCALAPPDATA";
#else
    const char* variable = "XDG_DATA_HOME";
#endif
    const auto before = qgetenv(variable);
    qputenv(variable, QByteArray::fromStdString((folder / "").string()));
    std::filesystem::create_directories(folder / "SPARK3D");
    std::ofstream(folder / "SPARK3D" / "assistant.json") << json{{"port", port}};
    const auto answer = Call("get_model_from_cad", {{"program", "spark3d"}});
    EXPECT_EQ(answer["isError"], false) << TextOf(answer);
    EXPECT_EQ(window->Project().model.roots.size(), 2U);
    spark.stop();
    thread.join();
    EXPECT_NE(TextOf(Call("get_model_from_cad", {{"program", "spark3d"}})).find("does not answer"), std::string::npos);
    before.isNull() ? qunsetenv(variable) : qputenv(variable, before);
}

TEST_F(Assistant, ObeysThePerson) {
    window->ShowProject(TwoParts(), {});
    auto* connection = window->findChild<instructor::desktop::AssistantConnection*>();
    connection->SetLookOnly(true);
    EXPECT_NE(TextOf(Call("set_title", {{"title", "New"}})).find("only lets you look"), std::string::npos);
    EXPECT_EQ(Call("get_instruction")["isError"], false);
    connection->SetLookOnly(false);
    QDialog open(window.get());
    open.setWindowTitle(QStringLiteral("Stations"));
    open.open();
    EXPECT_NE(TextOf(Call("set_title", {{"title", "New"}})).find("Stations"), std::string::npos);
    open.close();
    EXPECT_EQ(Call("set_title", {{"title", "New"}})["isError"], false);
    connection->Stop();
    EXPECT_NE(TextOf(Call("get_instruction")).find("open Spark Assembler Author"), std::string::npos);
    EXPECT_EQ(window->Project().title, "New");
}

TEST_F(Assistant, StopsWhileAProgramWaits) {
    auto* connection = window->findChild<instructor::desktop::AssistantConnection*>();
    const json message{{"jsonrpc", "2.0"}, {"id", 1}, {"method", "tools/call"}, {"params", {{"name", "list_tools"}}}};
    auto answer = QtConcurrent::run([file = folder / "assistant.json", text = message.dump()] { return instructor::assistant::Bridge(file).Answer(text); });
    QThread::msleep(300); // The call waits for this thread now.
    connection->Stop();   // It would never come back if it waited for the call.
    EXPECT_FALSE(connection->IsRunning());
    answer.waitForFinished();
    EXPECT_EQ(json::parse(answer.result())["result"]["isError"], true);
}

TEST_F(Assistant, WindowShowsTheStateAndTheCalls) {
    window->findChild<QAction*>(QStringLiteral("connectAssistant"))->trigger();
    auto* dialog = window->findChild<QDialog*>(QStringLiteral("assistantDialog"));
    ASSERT_NE(dialog, nullptr);
    EXPECT_FALSE(dialog->isModal()); // Author stays usable.
    EXPECT_FALSE(window->findChild<QLabel*>(QStringLiteral("assistantBadge"))->isHidden());
    EXPECT_EQ(Call("list_tools", {{"search", "hex key"}})["isError"], false);
    EXPECT_EQ(Call("get_instruction")["isError"], true);
    auto* log = dialog->findChild<QListWidget*>(QStringLiteral("assistantLog"));
    ASSERT_TRUE(QTest::qWaitFor([log] { return log->count() == 2; }));
    EXPECT_TRUE(log->item(1)->text().contains(QStringLiteral("No model")));
    dialog->findChild<QPushButton*>(QStringLiteral("assistantToggle"))->click();
    EXPECT_TRUE(window->findChild<QLabel*>(QStringLiteral("assistantBadge"))->isHidden());
}

} // namespace
