#include "voice_control.hpp"

#include <gtest/gtest.h>

#include <QCoreApplication>
#include <QTest>

#include <atomic>
#include <cmath>
#include <string>
#include <vector>

namespace {

using instructor::shared::Recognizer;
using instructor::shared::VoiceControl;
using instructor::voice::Action;
using instructor::voice::Command;

/// Hears the same words in each phrase.
class FakeRecognizer final : public Recognizer {
public:
    explicit FakeRecognizer(std::string words, bool works = true) : words_(std::move(words)), works_(works) {}
    [[nodiscard]] std::string Name() const override { return "Fake"; }
    [[nodiscard]] bool IsAvailable() const override { return works_; }
    [[nodiscard]] spark3d::services::voice::SttResult Transcribe(const std::vector<std::int16_t>&) override { return {works_, words_, Name(), {}}; }

private:
    std::string words_;
    bool works_;
};

/// A second of a loud tone between silence, which counts as a phrase
std::vector<std::int16_t> Phrase() {
    constexpr int kRate = spark3d::services::voice::kSpeechRateHz;
    std::vector<std::int16_t> sound(static_cast<std::size_t>(4 * kRate));
    for (int i = kRate; i < 2 * kRate; ++i) {
        sound[static_cast<std::size_t>(i)] = static_cast<std::int16_t>(8000.0 * std::sin(i * 0.2));
    }
    return sound;
}

struct Talk {
    explicit Talk(const std::string& words, bool works = true) : control(std::make_unique<FakeRecognizer>(words, works)) {
        QObject::connect(&control, &VoiceControl::commanded, &control, [this](const Command& command) { commands.push_back(command); });
        QObject::connect(&control, &VoiceControl::stateChanged, &control, [this] { hasAnswer = true; });
    }
    void Speak() {
        hasAnswer = false;
        control.Add(Phrase());
        EXPECT_TRUE(QTest::qWaitFor([this] { return hasAnswer; }, 10000));
        QCoreApplication::processEvents();
    }
    VoiceControl control;
    std::vector<Command> commands;
    bool hasAnswer = false;
};

TEST(VoiceControl, GivesTheCommandInAPhrase) {
    Talk talk("Go to step 3.");
    talk.Speak();
    ASSERT_EQ(talk.commands.size(), 1U);
    EXPECT_EQ(talk.commands[0], (Command{Action::GoToStep, {}, {}, 3}));
    EXPECT_EQ(talk.control.Status(), QStringLiteral("Go to step 3."));
}

TEST(VoiceControl, ShowsWordsThatAreNoCommand) {
    Talk talk("Nice weather today.");
    talk.Speak();
    EXPECT_TRUE(talk.commands.empty());
    EXPECT_TRUE(talk.control.Status().contains(QStringLiteral("Nice weather today.")));
}

TEST(VoiceControl, KnowsWhenItDictates) {
    Talk talk("Start dictation.");
    talk.Speak();
    EXPECT_TRUE(talk.control.IsDictating());
    talk.Speak();
    ASSERT_EQ(talk.commands.size(), 2U);
    EXPECT_EQ(talk.commands[1], (Command{Action::Write, "Start dictation."})) << "Now it is text";
}

TEST(VoiceControl, SaysWhenItCannotListen) {
    Talk talk("", false);
    talk.control.start();
    EXPECT_FALSE(talk.control.IsListening());
    EXPECT_FALSE(talk.control.Status().isEmpty());
    talk.Speak();
    EXPECT_TRUE(talk.commands.empty());
}

} // namespace

int main(int argc, char* argv[]) {
    testing::InitGoogleTest(&argc, argv);
    QCoreApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
