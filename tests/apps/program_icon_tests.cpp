#include "program_icon.hpp"

#include <gtest/gtest.h>

#include <QGuiApplication>
#include <QImage>
#include <QPixmap>

namespace {

using instructor::shared::ProgramIcon;

QImage Picture(const QString& name, int pixels) {
    return ProgramIcon(name).pixmap(QSize(pixels, pixels), 1.0).toImage();
}

TEST(ProgramIcon, IsDrawnInEverySize) {
    for (const auto& name : {QStringLiteral("author"), QStringLiteral("operator"), QStringLiteral("instructor")}) {
        for (const int pixels : {16, 32, 48, 256}) {
            const QImage picture = Picture(name, pixels);
            ASSERT_EQ(picture.size(), QSize(pixels, pixels)) << name.toStdString();
            EXPECT_LT(picture.pixelColor(0, 0).alpha(), 40) << "The corners are round";
            const QColor ground = picture.pixelColor(pixels / 12, pixels / 2);
            EXPECT_GT(ground.blue(), 2 * ground.red()) << "Royal blue";
        }
    }
}

TEST(ProgramIcon, TellsTheProgramsApart) {
    EXPECT_NE(Picture(QStringLiteral("author"), 16), Picture(QStringLiteral("operator"), 16));
    EXPECT_NE(Picture(QStringLiteral("author"), 16), Picture(QStringLiteral("instructor"), 16));
}

TEST(ProgramIcon, IsEmptyForAnotherName) {
    EXPECT_TRUE(ProgramIcon(QStringLiteral("something")).isNull());
}

TEST(ProgramLogo, IsSharpAtTheScaleOfTheScreen) {
    const QPixmap logo = instructor::shared::ProgramLogo(104, 2.0);
    EXPECT_EQ(logo.height(), 208);
    EXPECT_EQ(logo.deviceIndependentSize().height(), 104);
    EXPECT_GT(logo.width(), 2 * logo.height()) << "The whole name";
    int gold = 0;
    const QImage picture = logo.toImage();
    for (int x = 0; x < picture.width(); ++x) {
        const QColor color = picture.pixelColor(x, picture.height() * 2 / 3);
        gold += color.red() > 200 && color.blue() < 130 ? 1 : 0;
    }
    EXPECT_GT(gold, picture.width() / 5) << "The letters";
}

} // namespace

int main(int argc, char* argv[]) {
    QGuiApplication app(argc, argv); // Pixmaps need it.
    testing::InitGoogleTest(&argc, argv);
    return RUN_ALL_TESTS();
}
