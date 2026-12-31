#include "appearance.hpp"

#include <QFontDatabase>
#include <QGuiApplication>
#include <QSettings>

#include <algorithm>
#include <array>
#include <string_view>

namespace instructor::tablet {

namespace {

constexpr auto kScheme = "look/scheme";
constexpr auto kMainColor = "look/mainColor";
constexpr auto kFont = "look/font";
constexpr auto kTextPercent = "look/textPercent";
constexpr double kLargestText = 1.8; // The author and the device can both enlarge it. Beyond this, the panels are too narrow.

QString Text(std::string_view text) {
    return QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size()));
}

QVariantMap Choice(const QString& name, const QString& value) {
    return {{QStringLiteral("name"), name}, {QStringLiteral("value"), value}};
}

const core::ReadyLook* ReadyLookOf(const QString& id) {
    const auto found = std::ranges::find(core::kReadyLooks, id.toStdString(), &core::ReadyLook::id);
    return found == core::kReadyLooks.end() ? nullptr : &*found;
}

} // namespace

Appearance::Appearance(QObject* parent) : QObject(parent) {
    const QSettings settings;
    scheme_ = settings.value(kScheme).toString();
    mainColor_ = settings.value(kMainColor).toString();
    font_ = settings.value(kFont).toString();
    textPercent_ = std::clamp(settings.value(kTextPercent, 100).toInt(), core::kLeastTextPercent, core::kMostTextPercent);
    Update();
}

void Appearance::SetPlayer(Player* player) {
    if (player_ == player) {
        return;
    }
    if (player_) {
        player_->disconnect(this);
    }
    player_ = player;
    if (player_) {
        connect(player_, &Player::projectChanged, this, &Appearance::Update);
    }
    emit playerChanged();
    Update();
}

template <typename Value>
void Appearance::Choose(Value& current, const Value& wanted, const char* setting) {
    if (current != wanted) {
        current = wanted;
        QSettings().setValue(setting, wanted);
        Update();
    }
}

void Appearance::SetScheme(const QString& scheme) {
    Choose(scheme_, scheme, kScheme);
}

void Appearance::SetMainColor(const QString& color) {
    Choose(mainColor_, color, kMainColor);
}

void Appearance::SetFont(const QString& font) {
    Choose(font_, font, kFont);
}

void Appearance::SetTextPercent(int percent) {
    Choose(textPercent_, std::clamp(percent, core::kLeastTextPercent, core::kMostTextPercent), kTextPercent);
}

QVariantList Appearance::Schemes() {
    QVariantList all{Choice(tr("As in the instruction"), {})};
    for (const auto& ready : core::kReadyLooks) {
        all << Choice(tr(ready.name.data()), Text(ready.id));
    }
    return all;
}

QVariantList Appearance::MainColors() const {
    // No red, because that is for warnings.
    constexpr std::array kAll{std::pair{"Blue", "#1f6fe5"},   std::pair{"Light blue", "#6ea8ff"}, std::pair{"Teal", "#0f766e"},
                              std::pair{"Green", "#1f7a43"},  std::pair{"Light green", "#5fcf86"}, std::pair{"Orange", "#c2570c"},
                              std::pair{"Yellow", "#ffd400"}, std::pair{"Purple", "#7c3aed"},      std::pair{"Gray", "#4b5563"}};
    QVariantList colors;
    core::Look look = LookWithoutMainColor();
    for (const auto& [name, color] : kAll) {
        look.main = color;
        if (core::AreButtonsVisible(look)) {
            colors << Choice(tr(name), QString::fromLatin1(color));
        }
    }
    return colors;
}

QStringList Appearance::Fonts() {
    QStringList fonts;
    for (const auto& family : QFontDatabase::families(QFontDatabase::Latin)) {
        if (!QFontDatabase::isPrivateFamily(family) && QFontDatabase::isSmoothlyScalable(family)) {
            fonts << family;
        }
    }
    return fonts;
}

QString Appearance::Family() const {
    const QString wanted = QString::fromStdString(ShownLook().font);
    return wanted.isEmpty() ? QGuiApplication::font().family() : wanted;
}

double Appearance::TextScale() const {
    return std::min(ShownLook().textPercent * textPercent_ / 10000.0, kLargestText);
}

core::Look Appearance::OfInstruction() const {
    const auto project = player_ ? player_->Project() : nullptr;
    return project ? project->look : core::Look();
}

core::Look Appearance::LookWithoutMainColor() const {
    core::Look look = OfInstruction();
    if (const auto* ready = ReadyLookOf(scheme_)) {
        look = WithColorsOf(*ready, std::move(look));
    }
    if (!font_.isEmpty()) {
        look.font = font_.toStdString();
    }
    return look;
}

core::Look Appearance::ShownLook() const {
    const core::Look usual = LookWithoutMainColor();
    core::Look look = usual;
    look.main = mainColor_.toStdString();
    // Dark blue on a black screen, for example, would hide the buttons.
    return core::IsColorCode(look.main) && core::AreButtonsVisible(look) ? look : usual;
}

void Appearance::Update() {
    const auto colors = core::ColorsOf(ShownLook());
    const auto put = [this](const char* name, std::string_view color) { colors_[QString::fromLatin1(name)] = Text(color); };
    put("page", colors.page);
    put("panel", colors.panel);
    put("line", colors.line);
    put("ink", colors.ink);
    put("quiet", colors.quiet);
    put("accent", colors.accent);
    put("accentPressed", colors.accentPressed);
    put("accentInk", colors.accentInk);
    put("emphasis", colors.emphasis);
    put("warning", core::kWarningColor);
    put("caution", core::kCautionColor);
    put("warningStrong", core::kWarningStrong);
    put("cautionStrong", core::kCautionStrong);
    put("good", core::kGoodColor);
    put("noteInk", core::kNoteInk);
    emit changed();
}

} // namespace instructor::tablet
