// Shares a published folder on this computer only, and takes notes as Author does. For feedback_check.mjs.
//   instructor_share_notes <project> <published folder> <shop folder>
// Writes the address, and ends when its input ends.

#include "browser_notes.hpp"
#include "instructor/core/project_file.hpp"
#include "instructor/feedback/feedback.hpp"
#include "instructor/share/server.hpp"

#include <QCoreApplication>

#include <iostream>

int main(int argc, char** argv) {
    const QCoreApplication app(argc, argv); // Finds the part of Qt that reads JPEG files.
    if (argc != 4) {
        return 1;
    }
    const auto project = instructor::core::LoadProject(argv[1]);
    if (!project) {
        std::cerr << project.error << '\n';
        return 1;
    }
    instructor::share::Server server;
    const auto started = server.Start("127.0.0.1", argv[2], instructor::desktop::BrowserNotes(project.value, instructor::feedback::FeedbackIn(argv[3])));
    std::cout << (started ? started.value : started.error) << std::endl;
    std::cin.get();
    return started ? 0 : 1;
}
