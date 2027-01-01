#include "model_watch.hpp"

#include "instructor/cad/model_check.hpp"
#include "instructor/core/project_copy.hpp"

#include <QtConcurrentRun>

#include <utility>

namespace instructor::desktop {

ModelWatch::ModelWatch(const core::Project& project, QObject* parent) : QObject(parent), project_(project) {
    connect(&checking_, &QFutureWatcherBase::finished, this, &ModelWatch::Finish);
}

ModelWatch::~ModelWatch() {
    checking_.disconnect(this);
    checking_.waitForFinished();
}

void ModelWatch::Start() {
    ++number_;
    LookAtFile();
}

void ModelWatch::LookAtFile() {
    const auto& source = project_.model.source;
    fileState_ = source ? core::StateOf(source->file) : std::nullopt;
}

bool ModelWatch::HasFileChanged() const {
    const auto& source = project_.model.source;
    return source && core::StateOf(source->file) != fileState_;
}

void ModelWatch::Check(bool wasAsked) {
    const auto& source = project_.model.source;
    wasAsked_ = source && (wasAsked_ || wasAsked);
    if (!source || checking_.isRunning()) { // The end of the running one looks whether it was for this model.
        return;
    }
    LookAtFile();
    core::Model model;
    if (fileState_) { // Otherwise there is nothing to compare with.
        auto copy = core::CopyForComparing(project_);
        if (!copy) {
            emit message(tr("There is not enough memory to compare the model."));
            return;
        }
        model = std::move(*copy);
    }
    model.source = source;
    checkedNumber_ = number_;
    emit message(tr("Comparing with %1...").arg(QString::fromStdU16String(source->file.filename().u16string())));
    checking_.setFuture(QtConcurrent::run([before = std::move(model)] { return std::make_shared<cad::ModelCheck>(cad::CheckModel(before)); }));
}

void ModelWatch::Finish() {
    if (checkedNumber_ != number_) { // Another instruction or another file since
        Check(false);
        return;
    }
    const auto check = checking_.result();
    emit finished(check, std::exchange(wasAsked_, false));
}

} // namespace instructor::desktop
