#include "app_look_dialog.hpp"
#include "look_dialog.hpp"
#include "main_window.hpp"
#include "step_sheet.hpp"

#include <gtest/gtest.h>

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QLabel>
#include <QPalette>
#include <QPushButton>
#include <QSettings>
#include <QSpinBox>
#include <QTimer>

#include <cmath>
#include <cstdlib>

namespace {

using instructor::core::Look;
using instructor::desktop::AppLook;
using instructor::desktop::AppLookDialog;
using instructor::desktop::LookDialog;
using instructor::desktop::MainWindow;

/// Settings that belong to one test, and the look from before
class OwnSettings {
public:
    OwnSettings() {
        QCoreApplication::setOrganizationName(QStringLiteral("InstructorLookTests"));
        QSettings().clear();
    }
    ~OwnSettings() {
        instructor::desktop::Apply({});
        QSettings().clear();
        QCoreApplication::setOrganizationName(name_);
    }
    OwnSettings(const OwnSettings&) = delete;
    OwnSettings& operator=(const OwnSettings&) = delete;

private:
    QString name_ = QCoreApplication::organizationName();
};

/// Presses the button for a color, and answers the color window that it opens. False if none opened
bool ChooseColor(const QWidget& dialog, const QString& button, const QColor& color, bool agree) {
    bool opened = false;
    QTimer::singleShot(0, [&] {
        if (auto* window = qobject_cast<QColorDialog*>(QApplication::activeModalWidget())) {
            opened = true;
            window->setCurrentColor(color);
            agree ? window->accept() : window->reject();
        }
    });
    for (auto* each : dialog.findChildren<QPushButton*>()) {
        if (each->accessibleName() == button) {
            each->click();
        }
    }
    return opened;
}

TEST(LookDialog, TakesTheColorsFromTheColorWindow) {
    LookDialog dialog({}, nullptr);
    ASSERT_TRUE(ChooseColor(dialog, "Main color", QColor("#7a1f5c"), true));
    ASSERT_TRUE(ChooseColor(dialog, "Text", QColor("#101010"), true));
    ASSERT_TRUE(ChooseColor(dialog, "Panels", QColor("#fafafa"), true));
    ASSERT_TRUE(ChooseColor(dialog, "Background", QColor("#e0e0ff"), true));
    const Look chosen{"", 100, "#7a1f5c", "#101010", "#fafafa", "#e0e0ff"};
    EXPECT_EQ(dialog.Look(), chosen);
    ASSERT_TRUE(ChooseColor(dialog, "Main color", QColor("#ff0000"), false));
    EXPECT_EQ(dialog.Look(), chosen) << "Cancel changes nothing";
}

TEST(LookDialog, TheTickSavesTheLookForNewInstructions) {
    const OwnSettings settings;
    MainWindow window;
    window.ShowProject({}, {});
    const auto choose = [&window](int percent, bool forNewOnes) {
        QTimer::singleShot(0, [=] {
            if (auto* dialog = qobject_cast<LookDialog*>(QApplication::activeModalWidget())) {
                dialog->findChild<QSpinBox*>("textSize")->setValue(percent);
                dialog->findChild<QCheckBox*>("forNewOnes")->setChecked(forNewOnes);
                dialog->accept();
            }
        });
        window.findChild<QAction*>("look")->trigger();
        return window.Project().look.textPercent;
    };
    EXPECT_EQ(choose(140, false), 140);
    EXPECT_EQ(instructor::desktop::LookForNewInstructions(), Look());
    EXPECT_EQ(choose(120, true), 120);
    EXPECT_EQ(instructor::desktop::LookForNewInstructions().textPercent, 120);
}

TEST(LookDialog, ChoosesAReadyLookAndKeepsTheRest) {
    LookDialog dialog({"", 120, "#123456", "", "", ""}, nullptr);
    auto& ready = *dialog.findChild<QComboBox*>("readyLook");
    EXPECT_EQ(ready.currentIndex(), -1) << "Own colors";
    ready.setCurrentIndex(1);
    emit ready.activated(1);
    EXPECT_EQ(dialog.Look(), WithColorsOf(instructor::core::kReadyLooks[1], {"", 120, "", "", "", ""}));
    dialog.findChild<QSpinBox*>("textSize")->setValue(140);
    EXPECT_EQ(dialog.Look().textPercent, 140);
    EXPECT_EQ(ready.currentIndex(), 1) << "The size is no color";
    dialog.findChild<QCheckBox*>("ownFont")->setChecked(true);
    dialog.findChild<QCheckBox*>("ownFont")->setChecked(false);
    EXPECT_TRUE(dialog.Look().font.empty());
}

TEST(LookDialog, WarnsAboutTextThatNobodyCanRead) {
    EXPECT_TRUE(LookDialog({}, nullptr).findChild<QLabel*>("lookProblems")->text().isEmpty());
    LookDialog pale({"", 100, "", "#eeeeee", "", ""}, nullptr);
    EXPECT_FALSE(pale.findChild<QLabel*>("lookProblems")->text().isEmpty());
}

TEST(LookDialog, NewInstructionsCanBeginWithALook) {
    const OwnSettings settings;
    EXPECT_EQ(instructor::desktop::LookForNewInstructions(), Look());
    const Look look{"Arial", 110, "#1f7a43", "", "#fffdf8", ""};
    instructor::desktop::SetLookForNewInstructions(look);
    EXPECT_EQ(instructor::desktop::LookForNewInstructions(), look);
}

TEST(LookDialog, TheLookBelongsToTheProject) {
    MainWindow window;
    auto* action = window.findChild<QAction*>("look");
    ASSERT_NE(action, nullptr);
    EXPECT_FALSE(action->isEnabled()) << "There is no instruction yet";
    window.ShowProject({}, {});
    EXPECT_TRUE(action->isEnabled());
    window.SetLook({});
    EXPECT_FALSE(window.isWindowModified()) << "It had that look before";
    window.SetLook({"", 100, "#1f7a43", "", "", ""});
    EXPECT_TRUE(window.isWindowModified());
    EXPECT_EQ(window.Project().look.main, "#1f7a43");
}

TEST(LookDialog, ASheetHasTheColorsAndTheSize) {
    instructor::core::Project project;
    auto& step = project.AddStep(0);
    step.title = "Press the bearing in";
    step.text = std::string(400, 'x') + " " + std::string(400, 'x');
    const auto usual = instructor::desktop::MakeStepSheet(project, 0, {}, {});
    project.look = {"", 160, "#ff0000", "", "", ""};
    const auto large = instructor::desktop::MakeStepSheet(project, 0, {}, {});
    EXPECT_GT(large.height(), usual.height());
    const auto hasRed = [](const QImage& sheet) {
        for (int y = 0; y < sheet.height(); ++y) {
            for (int x = 0; x < sheet.width(); ++x) {
                if (sheet.pixelColor(x, y) == QColor(Qt::red)) {
                    return true;
                }
            }
        }
        return false;
    };
    EXPECT_TRUE(hasRed(large)) << "The title has the main color";
    EXPECT_FALSE(hasRed(usual));
    EXPECT_EQ(large.pixelColor(2, 2), QColor(Qt::white));
}

TEST(AppLook, ListsLookTheSameWhileTheAuthorWorksInAnother) {
    const OwnSettings settings;
    for (const char* scheme : {"", "light", "dark"}) {
        instructor::desktop::Apply({QString::fromLatin1(scheme), {}, {}, 0});
        const QPalette palette = QApplication::palette();
        const auto color = [&palette](QPalette::ColorGroup group, QPalette::ColorRole role) { return palette.color(group, role); };
        EXPECT_EQ(color(QPalette::Active, QPalette::AlternateBase), color(QPalette::Inactive, QPalette::AlternateBase)) << scheme;
        const auto chosen = color(QPalette::Inactive, QPalette::Highlight);
        const auto plain = color(QPalette::Inactive, QPalette::Base);
        const int differs = std::abs(chosen.red() - plain.red()) + std::abs(chosen.green() - plain.green()) + std::abs(chosen.blue() - plain.blue());
        EXPECT_GT(differs, 60) << scheme << ": the chosen step must be seen";
    }
}

TEST(AppLook, AnEmptyCheckBoxIsNotFilledWithTheMainColor) {
    const OwnSettings settings;
    // As the platform does on a dark Windows
    QPalette filled = QApplication::palette();
    filled.setColor(QPalette::Base, filled.color(QPalette::Accent));
    QApplication::setPalette(filled, "QCheckBox");
    for (const char* scheme : {"", "light", "dark", "contrast"}) {
        instructor::desktop::Apply({QString::fromLatin1(scheme), {}, {}, 0});
        const QPalette palette = QCheckBox().palette();
        EXPECT_GT(std::abs(palette.color(QPalette::Base).lightnessF() - palette.color(QPalette::Text).lightnessF()), 0.5F) << scheme << ": the tick can be seen";
        EXPECT_NE(palette.color(QPalette::Base), palette.color(QPalette::Accent)) << scheme;
    }
}

TEST(AppLook, IsTheSameAfterARestart) {
    const OwnSettings settings;
    const QString font = QApplication::font().family();
    {
        AppLookDialog dialog({}, nullptr);
        auto& scheme = *dialog.findChild<QComboBox*>("scheme");
        scheme.setCurrentIndex(scheme.findData(QStringLiteral("dark")));
        dialog.findChild<QCheckBox*>("ownMain")->setChecked(true);
        ASSERT_TRUE(ChooseColor(dialog, "Main color", QColor("#7a1f5c"), true));
        dialog.findChild<QCheckBox*>("ownFont")->setChecked(true);
        dialog.findChild<QSpinBox*>("points")->setValue(15);
        dialog.accept();
    }
    const QPalette chosen = QApplication::palette();
    EXPECT_EQ(chosen.color(QPalette::Highlight), QColor("#7a1f5c"));
    instructor::desktop::Apply({}); // As in a program that has just started
    ASSERT_NE(QApplication::palette().color(QPalette::Highlight), chosen.color(QPalette::Highlight));

    const auto saved = instructor::desktop::LoadAppLook();
    EXPECT_EQ(saved, (AppLook{"dark", "#7a1f5c", font, 15}));
    instructor::desktop::Apply(saved);
    for (const auto role : {QPalette::Window, QPalette::Base, QPalette::Text, QPalette::Highlight}) {
        EXPECT_EQ(QApplication::palette().color(role), chosen.color(role));
    }
    EXPECT_EQ(QApplication::font().pointSize(), 15);
}

TEST(AppLook, ShowsAtOnceAndCancelTakesItBack) {
    const OwnSettings settings;
    const auto window = [] { return QApplication::palette().color(QPalette::Window); };
    const QColor before = window();
    const int points = instructor::desktop::SystemPoints();
    {
        AppLookDialog dialog({}, nullptr);
        auto& scheme = *dialog.findChild<QComboBox*>("scheme");
        scheme.setCurrentIndex(scheme.findData(QStringLiteral("dark")));
        dialog.findChild<QSpinBox*>("points")->setValue(points + 3);
        EXPECT_LT(window().lightness(), 60);
        EXPECT_EQ(QApplication::font().pointSize(), points + 3);
        dialog.reject();
    }
    EXPECT_EQ(window(), before);
    EXPECT_EQ(instructor::desktop::LoadAppLook(), AppLook());

    AppLookDialog dialog({}, nullptr);
    auto& scheme = *dialog.findChild<QComboBox*>("scheme");
    scheme.setCurrentIndex(scheme.findData(QStringLiteral("contrast")));
    dialog.findChild<QCheckBox*>("ownMain")->setChecked(true);
    dialog.accept();
    const auto saved = instructor::desktop::LoadAppLook();
    EXPECT_EQ(saved.scheme, "contrast");
    EXPECT_EQ(saved.main, "#ffd400") << "It begins with the color of the scheme";
    EXPECT_EQ(saved.points, 0) << "The size of the system";
}

} // namespace
