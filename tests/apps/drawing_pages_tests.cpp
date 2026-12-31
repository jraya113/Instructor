#include "drawing_pages.hpp"

#include <gtest/gtest.h>

#include <QBuffer>
#include <QGuiApplication>
#include <QPainter>
#include <QPdfWriter>

namespace {

using instructor::shared::DrawingPages;

/// Two pages of A4. The second one is red.
std::string TwoPages() {
    QByteArray bytes;
    QBuffer buffer(&bytes);
    buffer.open(QIODevice::WriteOnly);
    QPdfWriter writer(&buffer);
    writer.setPageSize(QPageSize(QPageSize::A4));
    writer.setPageMargins({0, 0, 0, 0});
    QPainter painter(&writer);
    writer.newPage();
    painter.fillRect(QRect(0, 0, writer.width(), writer.height()), Qt::red);
    painter.end();
    return bytes.toStdString();
}

QColor MiddleOf(const QImage& image) {
    return image.pixelColor(image.width() / 2, image.height() / 2);
}

TEST(DrawingPages, ShowsThePagesOfAPdf) {
    const DrawingPages pages(TwoPages());
    ASSERT_EQ(pages.Count(), 2);
    const QImage first = pages.Render(1, 1000);
    EXPECT_EQ(first.height(), 1000) << "A4 stands upright";
    EXPECT_NEAR(first.width(), 707, 2);
    EXPECT_EQ(MiddleOf(first), QColor(Qt::white));
    EXPECT_EQ(MiddleOf(pages.Render(2, 100)), QColor(Qt::red));
    EXPECT_TRUE(pages.Render(0, 100).isNull());
    EXPECT_TRUE(pages.Render(3, 100).isNull());
}

TEST(DrawingPages, ShowsSvgOnWhite) {
    const DrawingPages pages(R"(<?xml version="1.0"?><!-- A comment --><svg xmlns="http://www.w3.org/2000/svg" width="200" height="100" viewBox="0 0 200 100">)"
                             R"(<rect x="50" y="25" width="100" height="50" fill="#0000ff"/></svg>)");
    ASSERT_EQ(pages.Count(), 1);
    const QImage image = pages.Render(1, 400);
    EXPECT_EQ(image.size(), QSize(400, 200));
    EXPECT_EQ(MiddleOf(image), QColor(Qt::blue));
    EXPECT_EQ(image.pixelColor(2, 2), QColor(Qt::white));
}

TEST(DrawingPages, HasNoPagesWhenDamaged) {
    for (const char* damaged : {"%PDF-1.7 and then nothing", "<svg xmlns=\"", "Something else", ""}) {
        EXPECT_EQ(DrawingPages(damaged).Count(), 0) << damaged;
        EXPECT_TRUE(DrawingPages(damaged).Render(1, 100).isNull()) << damaged;
    }
}

} // namespace

int main(int argc, char* argv[]) {
    testing::InitGoogleTest(&argc, argv);
    QGuiApplication app(argc, argv);
    return RUN_ALL_TESTS();
}
