#include "file_reader.hpp"

#include "instructor/cad/open_model.hpp"

#include <QtConcurrentRun>

#include <filesystem>
#include <utility>

namespace instructor::desktop {

FileReader::FileReader(QObject* parent) : QObject(parent) {
    connect(&reading_, &QFutureWatcherBase::finished, this, [this] {
        const auto found = reading_.result(); // Stays when the next reading begins meanwhile
        found->wanted = std::exchange(wanted_, {});
        found->state = state_;
        emit finished(found);
    });
}

FileReader::~FileReader() {
    reading_.disconnect(this);
    reading_.waitForFinished();
}

void FileReader::Read(Wanted wanted) {
    wanted_ = std::move(wanted);
    const std::filesystem::path file(wanted_.path.toStdU16String());
    state_ = core::StateOf(file);
    const bool mayAsk = !wanted_.tell && !wanted_.document;
    reading_.setFuture(QtConcurrent::run([file, document = wanted_.document, mayAsk] {
        auto found = std::make_shared<Found>();
        if (mayAsk) {
            if (auto models = cad::ModelsIn(file); models.size() > 1) {
                found->choices = std::move(models);
                return found;
            }
        }
        found->result = cad::OpenProject(file, document);
        return found;
    }));
}

} // namespace instructor::desktop
