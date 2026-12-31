#include "instructor/voice/conversation.hpp"

#include <gtest/gtest.h>

namespace {

using instructor::voice::Action;
using instructor::voice::Command;
using instructor::voice::Conversation;
using instructor::voice::WithPhrase;

TEST(Conversation, WritesAllThatIsSaidDuringDictation) {
    Conversation talk;
    EXPECT_EQ(talk.Hear("Next step.").action, Action::NextStep);
    EXPECT_EQ(talk.Hear("Start dictation.").action, Action::StartDictation);
    EXPECT_TRUE(talk.IsDictating());
    EXPECT_EQ(talk.Hear(" Next step. "), (Command{Action::Write, "Next step."})) << "This is text now";
    EXPECT_EQ(talk.Hear("  "), Command{});
    EXPECT_EQ(talk.Hear("Stop dictation.").action, Action::StopDictation);
    EXPECT_EQ(talk.Hear("Next step.").action, Action::NextStep);
}

TEST(Conversation, CanEndDictationInOtherWays) {
    Conversation talk;
    (void)talk.Hear("Dictate");
    EXPECT_EQ(talk.Hear("Stop listening.").action, Action::StopListening);
    EXPECT_FALSE(talk.IsDictating());
    (void)talk.Hear("Dictate");
    talk.Reset();
    EXPECT_FALSE(talk.IsDictating());
}

TEST(Conversation, PutsSpacesBetweenPhrases) {
    EXPECT_EQ(WithPhrase("", "Turn it."), "Turn it.");
    EXPECT_EQ(WithPhrase("Turn it.", "Then stop."), "Turn it. Then stop.");
    EXPECT_EQ(WithPhrase("Turn it.\n", "Then stop."), "Turn it.\nThen stop.");
}

} // namespace
