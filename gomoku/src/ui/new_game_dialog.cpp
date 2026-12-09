#include "ui/new_game_dialog.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QDialog>
#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QVBoxLayout>
#include <cstdint>
#include <initializer_list>

namespace gomoku {
namespace {

struct Option {
    const char* label;
    int value;
};

struct Segments {
    QLabel* label;
    QWidget* row;
    QButtonGroup* group;
};

Segments addSegments(QVBoxLayout& layout, const char* label, std::initializer_list<Option> options,
                     int selected) {
    auto* heading = new QLabel(label);
    heading->setObjectName("fieldLabel");
    auto* row = new QWidget;
    row->setObjectName("segments");
    row->setAccessibleName(label);
    auto* group = new QButtonGroup(row);
    auto* buttons = new QHBoxLayout(row);
    buttons->setContentsMargins(3, 3, 3, 3);
    buttons->setSpacing(3);
    for (const auto& option : options) {
        auto* button = new QPushButton(QString::fromUtf8(option.label), row);
        button->setCheckable(true);
        button->setAutoDefault(false);
        group->addButton(button, option.value);
        button->setChecked(option.value == selected);
        buttons->addWidget(button, 1);
    }
    auto* field = new QVBoxLayout;
    field->setSpacing(6);
    field->addWidget(heading);
    field->addWidget(row);
    layout.addLayout(field);
    return {heading, row, group};
}

enum Preset : std::uint8_t { Project, Free, Custom };

constexpr Rules freeRules{false, false, false};

} // namespace

std::optional<Settings> chooseGameSettings(QWidget* parent, const Settings& current) {
    QDialog dialog(parent);
    dialog.setObjectName("newGameDialog");
    dialog.setWindowTitle("New game");
    dialog.setMinimumWidth(410);
    dialog.setStyleSheet(R"(
        QDialog#newGameDialog { background: #20221f; }
        QLabel, QPushButton, QCheckBox { color: #e8e6df; font-size: 13px; }
        QLabel#dialogTitle { font-size: 24px; font-weight: 700; }
        QLabel#fieldLabel { color: #afafa6; font-size: 11px; font-weight: 700; }
        QWidget#segments, QWidget#ruleOptions { background: #171916; border-radius: 10px; }
        QPushButton { background: transparent; border: 1px solid transparent; border-radius: 7px;
                      min-height: 30px; padding: 0 8px; font-weight: 600; }
        QPushButton:hover { background: #2e342e; }
        QPushButton:focus { border-color: #a0dec0; }
        QWidget#segments QPushButton:checked, QPushButton#startGame {
            background: #51ad86; color: #102019;
        }
        QPushButton#startGame:hover { background: #68be99; }
        QWidget#segments QPushButton:disabled { color: #82867e; background: transparent; }
        QWidget#segments QPushButton:checked:disabled { background: #2b3c32; color: #adb9b0; }
        QCheckBox { spacing: 8px; }
        QCheckBox:disabled { color: #bebeb4; }
        QPushButton#startGame, QPushButton#cancel { min-height: 36px; padding: 0 20px; }
    )");

    QVBoxLayout layout(&dialog);
    layout.setContentsMargins(22, 16, 22, 16);
    layout.setSpacing(13);
    auto* title = new QLabel("New game", &dialog);
    title->setObjectName("dialogTitle");
    layout.addWidget(title);

    const auto mode = addSegments(layout, "MODE",
                                  {{"Vs computer", static_cast<int>(Mode::Computer)},
                                   {"2 players", static_cast<int>(Mode::Hotseat)},
                                   {"Watch AI", static_cast<int>(Mode::Spectator)}},
                                  static_cast<int>(current.mode));
    const auto human =
        addSegments(layout, "YOUR COLOR", {{"Black (first)", 0}, {"White", 1}}, current.humanSeat);
    const auto opening = addSegments(layout, "OPENING",
                                     {{"Standard", static_cast<int>(Opening::Standard)},
                                      {"Swap", static_cast<int>(Opening::Swap)},
                                      {"Pro", static_cast<int>(Opening::Pro)},
                                      {"Swap2", static_cast<int>(Opening::Swap2)}},
                                     static_cast<int>(current.opening));
    const auto clock = addSegments(layout, "CLOCK",
                                   {{"Untimed", static_cast<int>(TimeControl::Untimed)},
                                    {"5 min", static_cast<int>(TimeControl::FiveMinutes)},
                                    {"10 min + 5 s", static_cast<int>(TimeControl::TenPlusFive)}},
                                   static_cast<int>(current.time));
    const auto preset =
        addSegments(layout, "RULES", {{"Project rules", Project}, {"Free", Free}, {"Custom", Custom}},
                    current.rules == Rules{} ? Project : (current.rules == freeRules ? Free : Custom));

    auto* ruleOptions = new QWidget(&dialog);
    ruleOptions->setObjectName("ruleOptions");
    auto* checkboxes = new QVBoxLayout(ruleOptions);
    checkboxes->setContentsMargins(11, 10, 11, 10);
    checkboxes->setSpacing(6);
    auto* captures = new QCheckBox("Captures and ten-stone win", ruleOptions);
    auto* endgame = new QCheckBox("Captures can answer a line", ruleOptions);
    auto* doubleThree = new QCheckBox("Forbid double-threes", ruleOptions);
    for (auto* checkbox : {captures, endgame, doubleThree}) {
        const auto tintIndicator = [checkbox](bool checked) {
            QPalette palette = checkbox->palette();
            const QColor fill(checked ? "#51ad86" : "#30352f");
            palette.setColor(QPalette::Base, fill);
            palette.setColor(QPalette::Button, fill);
            palette.setColor(QPalette::Text, QColor(checked ? "#102019" : "#dce8df"));
            checkbox->setPalette(palette);
        };
        tintIndicator(false);
        QObject::connect(checkbox, &QCheckBox::toggled, &dialog, tintIndicator);
        checkboxes->addWidget(checkbox);
    }
    layout.addWidget(ruleOptions);

    Rules customRules = current.rules == freeRules ? Rules{} : current.rules;
    const auto updateChoices = [&] {
        const auto selectedMode = static_cast<Mode>(mode.group->checkedId());
        const auto selectedOpening = static_cast<Opening>(opening.group->checkedId());
        const bool swap = selectedOpening == Opening::Swap || selectedOpening == Opening::Swap2;
        const QString colorLabel = swap ? "YOUR SEAT" : "YOUR COLOR";
        human.label->setText(colorLabel);
        human.row->setAccessibleName(colorLabel);
        human.row->setEnabled(selectedMode == Mode::Computer);
        human.group->button(0)->setText(swap ? "First seat" : "Black (first)");
        human.group->button(1)->setText(swap ? "Second seat" : "White");
        clock.row->setEnabled(selectedMode != Mode::Spectator);
    };
    const auto updateRules = [&] {
        const int selected = preset.group->checkedId();
        const bool custom = selected == Custom;
        const Rules rules = custom ? customRules : (selected == Free ? freeRules : Rules{});
        captures->setChecked(rules.captures);
        endgame->setChecked(rules.endgameCapture);
        doubleThree->setChecked(rules.doubleThree);
        captures->setEnabled(custom);
        endgame->setEnabled(custom && rules.captures);
        doubleThree->setEnabled(custom);
    };
    const auto editRules = [&] {
        customRules = {captures->isChecked(), endgame->isChecked(), doubleThree->isChecked()};
        endgame->setEnabled(customRules.captures);
    };
    QObject::connect(mode.group, &QButtonGroup::idToggled, &dialog, updateChoices);
    QObject::connect(opening.group, &QButtonGroup::idToggled, &dialog, updateChoices);
    QObject::connect(preset.group, &QButtonGroup::idToggled, &dialog, [&](int, bool checked) {
        if (checked)
            updateRules();
    });
    for (auto* checkbox : {captures, endgame, doubleThree})
        QObject::connect(checkbox, &QCheckBox::clicked, &dialog, editRules);
    updateChoices();
    updateRules();

    auto* buttons = new QHBoxLayout;
    auto* cancel = new QPushButton("Cancel");
    cancel->setObjectName("cancel");
    cancel->setAutoDefault(false);
    auto* start = new QPushButton("Start game");
    start->setObjectName("startGame");
    buttons->addStretch();
    buttons->addWidget(cancel);
    buttons->addWidget(start);
    layout.addLayout(buttons);
    start->setDefault(true);
    QObject::connect(start, &QPushButton::clicked, &dialog, &QDialog::accept);
    QObject::connect(cancel, &QPushButton::clicked, &dialog, &QDialog::reject);
    mode.group->checkedButton()->setFocus();
    if (dialog.exec() != QDialog::Accepted)
        return std::nullopt;

    Settings settings;
    settings.mode = static_cast<Mode>(mode.group->checkedId());
    settings.opening = static_cast<Opening>(opening.group->checkedId());
    settings.humanSeat = human.group->checkedId();
    if (settings.mode != Mode::Spectator)
        settings.time = static_cast<TimeControl>(clock.group->checkedId());
    settings.rules = {captures->isChecked(), endgame->isChecked(), doubleThree->isChecked()};
    return settings;
}

} // namespace gomoku
