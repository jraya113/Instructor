#include "instructor/voice/commands.hpp"

#include <gtest/gtest.h>

namespace {

using instructor::voice::Action;
using instructor::voice::App;
using instructor::voice::Command;
using instructor::voice::ParseSpeech;

TEST(Speech, KnowsShortCommandsInTheStyleOfTheRecognizer) {
    EXPECT_EQ(ParseSpeech("Next step.").action, Action::NextStep);
    EXPECT_EQ(ParseSpeech(" next ").action, Action::NextStep);
    EXPECT_EQ(ParseSpeech("Okay, go to the next step, please!").action, Action::NextStep);
    EXPECT_EQ(ParseSpeech("Go back.").action, Action::PreviousStep);
    EXPECT_EQ(ParseSpeech("Show the tools.").action, Action::ShowTools);
    EXPECT_EQ(ParseSpeech("Stop.").action, Action::Stop);
    EXPECT_EQ(ParseSpeech("Stop listening.").action, Action::StopListening);
    EXPECT_EQ(ParseSpeech("What can I say?").action, Action::Help);
}

TEST(Speech, IgnoresTalkBesideTheDevice) {
    for (const auto* talk : {"", "...", "Who is next?", "The next step is hard.", "Can you stop that noise?", "I went back to the office.", "Please.",
                             "Step on it.", "Add a warning.", "Close the door.", "Step 5 is wrong."}) {
        EXPECT_EQ(ParseSpeech(talk), Command{}) << talk;
    }
}

TEST(Speech, GoesToAStepByItsNumber) {
    const auto step = [](int number) { return Command{Action::GoToStep, {}, {}, number}; };
    EXPECT_EQ(ParseSpeech("Go to step 12."), step(12));
    EXPECT_EQ(ParseSpeech("Step five"), step(5));
    EXPECT_EQ(ParseSpeech("Step number twenty-one."), step(21));
    EXPECT_EQ(ParseSpeech("Go to step two."), step(2));
    EXPECT_EQ(ParseSpeech("Step to."), step(2)) << "The recognizer cannot hear the difference";
    EXPECT_EQ(ParseSpeech("Step 0.").action, Action::None);
    EXPECT_EQ(ParseSpeech("Step 99999.").action, Action::None);
}

TEST(Speech, TakesTexts) {
    EXPECT_EQ(ParseSpeech("Add a step."), Command{Action::AddStep});
    EXPECT_EQ(ParseSpeech("Add a step called mount the block."), (Command{Action::AddStep, "Mount the block"}));
    EXPECT_EQ(ParseSpeech("Set the title to Fasten the M6 screws."), (Command{Action::SetTitle, "Fasten the M6 screws"}));
    EXPECT_EQ(ParseSpeech("Add a warning: the edges are sharp. Wear gloves."), (Command{Action::AddWarning, "The edges are sharp. Wear gloves."}));
    EXPECT_EQ(ParseSpeech("Add a check that both screws are tight."), (Command{Action::AddCheck, "Both screws are tight."}));
    EXPECT_EQ(ParseSpeech("Write, turn in both screws."), (Command{Action::Write, "Turn in both screws."}));
    EXPECT_EQ(ParseSpeech("Add a note: the Käfig goes in last."), (Command{Action::AddInfo, "The Käfig goes in last."}));
}

TEST(Speech, SplitsToolsFromTheirSettings) {
    EXPECT_EQ(ParseSpeech("Add tool torque wrench, 25 newton meters."), (Command{Action::AddTool, "Torque wrench", "25 Nm"}));
    EXPECT_EQ(ParseSpeech("Add a tool torque wrench set to 25 Nm."), (Command{Action::AddTool, "Torque wrench", "25 Nm"}));
    EXPECT_EQ(ParseSpeech("Add tool hex bit at 5 millimeters."), (Command{Action::AddTool, "Hex bit", "5 mm"}));
    EXPECT_EQ(ParseSpeech("Add the tool rubber mallet."), (Command{Action::AddTool, "Rubber mallet"}));
}

TEST(Speech, UnderstandsItsOwnExamples) {
    for (const auto app : {App::Author, App::Operator}) {
        for (const auto& example : instructor::voice::Examples(app)) {
            EXPECT_NE(ParseSpeech(example).action, Action::None) << example;
        }
    }
}

} // namespace
