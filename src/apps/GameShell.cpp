#include "GameShell.h"
#include "ui/UIFramework.h"

extern uint8_t* framebuffer;

using namespace UI;
using GameKit::SMALL;

namespace {
const char* const kHelpDone = "Done";
const char* const kHowToPlay = "How to play";
} // namespace

// ---------------------------------------------------------------------------
// Lifecycle
// ---------------------------------------------------------------------------

void GameShell::onCreate() {
    m_rng = Games::Random(GameKit::randomSeed());
    m_screen = TITLE;
    restore();
}

void GameShell::onDestroy() {
    m_clock.stop();
    persist();
}

void GameShell::draw() {
    m_drawn = -1;
    render();
}

bool GameShell::onBack() {
    if (m_screen == TITLE) return false;
    if (m_screen == HELP) {
        m_screen = m_helpReturn;
    } else {
        onLeave();
        m_screen = TITLE;
    }
    syncClock();
    persist();
    render();
    return true;
}

// ---------------------------------------------------------------------------
// Persistence
// ---------------------------------------------------------------------------

void GameShell::restore() {
    FILE* f = GameKit::openData((std::string(saveName()) + ".txt").c_str(), "r");
    if (!f) return;
    GameArchive a(f, false);
    a.tag(std::string(saveName()) + " " + std::to_string(saveVersion()));
    bool tagged = a.ok();
    int seconds = 0;
    a.ranged(m_resume, PLAY, lastScreen());
    a.ranged(seconds, 0, 360000);
    if (a.ok()) io(a);
    fclose(f);
    if (a.ok()) {
        m_clock.seconds = (uint32_t)seconds;
    } else {
        // A save from another version is simply ignored; a damaged one may
        // have been half read, so start again from defaults.
        if (tagged) forget();
        m_resume = PLAY;
    }
}

void GameShell::persist() {
    FILE* f = GameKit::openData((std::string(saveName()) + ".txt").c_str(), "w");
    if (!f) return;
    GameArchive a(f, true);
    a.tag(std::string(saveName()) + " " + std::to_string(saveVersion()));
    int seconds = (int)(m_clock.seconds > 360000 ? 360000 : m_clock.seconds);
    a.ranged(m_resume, PLAY, lastScreen());
    a.ranged(seconds, 0, 360000);
    io(a);
    fclose(f);
}

// ---------------------------------------------------------------------------
// Flow
// ---------------------------------------------------------------------------

void GameShell::syncClock() {
    bool run = m_screen >= PLAY && timed(m_screen);
    if (run && !m_clock.running) m_clock.start();
    else if (!run && m_clock.running) m_clock.stop();
}

void GameShell::show(int screen) {
    m_screen = screen;
    if (screen >= PLAY) m_resume = screen;
    syncClock();
    render();
}

void GameShell::openHelp() {
    m_helpReturn = m_screen;
    m_helpPage = 0;
    m_screen = HELP;
    syncClock();
    render();
}

void GameShell::handleTouch(int x, int y) {
    if (m_screen == HELP) {
        if (hitHeaderAction(x, y, kHelpDone)) {
            onBack();
            return;
        }
        int n = 0;
        helpPages(n);
        int step = n > 1 ? GameKit::hitPageFooter(x, y, m_helpPage, n) : 0;
        if (step) {
            m_helpPage += step;
            render();
        }
        return;
    }
    if (!m_headerAction.empty() && hitHeaderAction(x, y, m_headerAction)) {
        openHelp();
        return;
    }
    m_clock.tick();
    int action = A_NONE;
    for (size_t i = 0; i < m_buttons.size(); i++) {
        if (m_buttons[i].rect.contains(x, y)) {
            action = m_buttons[i].action;
            break;
        }
    }
    if (action == A_NONE) {
        if (y < HEADER_H || !onTap(x, y)) return;
    } else if (action == A_TITLE) {
        onLeave();
        show(TITLE);
    } else if (action == A_CONTINUE) {
        if (inProgress()) show(continueScreen(m_resume));
    } else if (action == A_HELP) {
        openHelp();
        return;
    } else {
        onAction(action);
    }
    persist();
}

void GameShell::render() {
    m_buttons.clear();
    m_headerAction.clear();
    auto content = [this]() {
        if (m_screen == HELP) drawHelp();
        else drawScreen();
    };
    Refresh how = m_screen == m_drawn ? FAST : refreshFor(m_screen);
    if (how == FULL) UIFramework::performFullScreenDraw(framebuffer, content);
    else if (how == QUICK) UIFramework::performQuickFullScreenDraw(framebuffer, content);
    else UIFramework::performFastPartialUpdate(framebuffer, 0, 0, W, H, content);
    m_drawn = m_screen;
}

// ---------------------------------------------------------------------------
// Shared screens
// ---------------------------------------------------------------------------

void GameShell::head(const std::string& title, const char* help) {
    m_headerAction = help ? help : "";
    header(title, true, m_headerAction);
}

void GameShell::drawHelp() {
    int n = 0;
    const HelpPage* pages = helpPages(n);
    header(kHowToPlay, true, kHelpDone);
    if (n <= 0) return;
    if (m_helpPage >= n) m_helpPage = n - 1;
    const HelpPage& p = pages[m_helpPage];
    const int tw = W - 2 * MARGIN;
    int y = HEADER_H + 26;
    text(p.title, MARGIN, y, FONT_TITLE - 2, BLACK, true);
    y += 54;
    std::string body = p.body;
    size_t start = 0;
    while (start <= body.size()) {
        size_t end = body.find('\n', start);
        if (end == std::string::npos) end = body.size();
        if (end > start) y = textWrapped(body.substr(start, end - start), MARGIN, y, tw, FONT_BODY, INK, 0, 9) + 16;
        start = end + 1;
    }
    drawHelpExtra(m_helpPage, y);
    if (n > 1) GameKit::pageFooter(m_helpPage, n);
}

void GameShell::drawTitle(const TitleInfo& info) {
    head(name(), kHowToPlay);

    // Buttons are anchored to the bottom; the emblem and introduction take
    // what is left, with the emblem shrinking when there is a lot to offer.
    const int optH = 84, optPitch = 96;
    int n = (int)info.options.size();
    int optionsTop = H - 24 - n * optPitch + (optPitch - optH);
    bool cont = inProgress();
    int labelY = optionsTop - 36;
    int blockTop = labelY - (cont ? optPitch : 0);

    const int tw = W - 2 * MARGIN - 8;
    const int gap = 7;
    int lh = lineHeight(SMALL) + gap;
    int introH = (int)wrapLines(info.intro, tw, SMALL).size() * lh;
    int recordH = info.record.empty() ? 0 : lineHeight(SMALL) + 12;
    int top = HEADER_H + 14;
    int room = blockTop - 14 - top - introH - recordH;
    int iconSize = room >= 190 ? 176 : (room >= 150 ? 136 : (room >= 114 ? 100 : (room >= 86 ? 72 : 0)));
    int used = iconSize + (iconSize ? 14 : 0) + introH + recordH;
    int slack = blockTop - 14 - top - used;
    int y = top + (slack > 0 ? (slack > 240 ? 80 : slack / 3) : 0);
    if (iconSize) {
        icon(info.icon, (W - iconSize) / 2, y, iconSize);
        y += iconSize + 14;
    }
    y = textWrapped(info.intro, MARGIN + 4, y, tw, SMALL, INK, 0, gap, true);
    if (!info.record.empty()) textCentered(ellipsize(info.record, tw, SMALL, true), W / 2, y + 6, SMALL, DARK, true);

    if (cont) {
        Rect c(MARGIN, blockTop, W - 2 * MARGIN, optH);
        option(c, "Continue", info.continueDetail, A_CONTINUE, true);
    }
    GameKit::sectionLabel(labelY, info.optionsLabel);
    for (int i = 0; i < n; i++) {
        Rect r(MARGIN, optionsTop + i * optPitch, W - 2 * MARGIN, optH);
        option(r, info.options[(size_t)i].title, info.options[(size_t)i].detail, info.options[(size_t)i].action,
               !cont && i == 0);
    }
}

// ---------------------------------------------------------------------------
// Controls
// ---------------------------------------------------------------------------

void GameShell::addButton(const Rect& r, int action) {
    Button b;
    b.rect = r;
    b.action = action;
    m_buttons.push_back(b);
}

void GameShell::button(const Rect& r, const std::string& label, int action, bool primary, bool enabled, float size) {
    UI::button(r, label, primary ? ButtonStyle::PRIMARY : ButtonStyle::SECONDARY, size, enabled);
    if (enabled) addButton(r, action);
}

void GameShell::option(const Rect& r, const std::string& title, const std::string& detail, int action, bool primary,
                       bool enabled) {
    GameKit::optionButton(r, title, detail, primary, enabled);
    if (enabled) addButton(r, action);
}

void GameShell::endButtons(const std::string& again, int againAction, const std::string& other, int otherAction) {
    int by = H - 16 - 68;
    if (other.empty()) {
        button(Rect(MARGIN, by, W - 2 * MARGIN, 68), again, againAction, true);
        return;
    }
    Rect a(MARGIN, by, (W - 2 * MARGIN - 16) * 3 / 5, 68);
    Rect b(a.x + a.w + 16, by, W - 2 * MARGIN - a.w - 16, 68);
    button(a, again, againAction, true);
    button(b, other, otherAction);
}

void GameShell::stepper(int y, const std::string& title, const std::string& detail, int firstAction, bool four) {
    const int bw = 56, bh = 60, gap = 6, n = four ? 4 : 2;
    int bx = W - MARGIN - n * bw - (n - 1) * gap;
    int tw = bx - MARGIN - 10;
    text(ellipsize(title, tw, FONT_BODY, true), MARGIN, y + 6, FONT_BODY, BLACK, true);
    text(ellipsize(detail, tw, SMALL), MARGIN, y + 6 + lineHeight(FONT_BODY) + 4, SMALL, DARK);
    for (int i = 0; i < n; i++) {
        Rect r(bx + i * (bw + gap), y + 10, bw, bh);
        fillRoundRect(r.x, r.y, r.w, r.h, 10, WHITE);
        strokeRoundRect(r.x, r.y, r.w, r.h, 10, 2, BLACK);
        int cx = r.x + bw / 2, cy = r.y + bh / 2;
        bool left = i < n / 2, twice = four && (i == 0 || i == 3);
        if (twice) {
            if (left) {
                chevronLeft(cx - 7, cy, 22);
                chevronLeft(cx + 7, cy, 22);
            } else {
                chevronRight(cx - 7, cy, 22);
                chevronRight(cx + 7, cy, 22);
            }
        } else if (left) {
            chevronLeft(cx, cy, 22);
        } else {
            chevronRight(cx, cy, 22);
        }
        addButton(Rect(r.x - gap / 2, y, bw + gap, bh + 20), firstAction + i);
    }
    hRule(y + 88);
}

int GameShell::card(int y, const std::string& headline, const std::string& body, int bodyLines) {
    int lh = lineHeight(SMALL) + 4;
    int n = (int)wrapLines(body, W - 2 * MARGIN - 36, SMALL).size();
    if (n > bodyLines) n = bodyLines;
    int h = 14 + lineHeight(FONT_TITLE - 2) + 6 + n * lh + 12;
    fillRoundRect(MARGIN, y, W - 2 * MARGIN, h, 14, PALE);
    text(ellipsize(headline, W - 2 * MARGIN - 36, FONT_TITLE - 2, true), MARGIN + 18, y + 12, FONT_TITLE - 2, BLACK,
         true);
    textWrapped(body, MARGIN + 18, y + 14 + lineHeight(FONT_TITLE - 2) + 6, W - 2 * MARGIN - 36, SMALL, INK,
                bodyLines, 4);
    return y + h;
}

void GameShell::meter(int y, const std::string& label, int pct, const std::string& value) {
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    text(label, MARGIN, y, SMALL, INK);
    textRight(value.empty() ? std::to_string(pct) + "%" : value, W - MARGIN, y, SMALL, pct < 35 ? BLACK : INK, true);
    progressBar(MARGIN + 140, y + 10, W - 2 * MARGIN - 140 - 84, 8, pct / 100.0f);
}

void GameShell::cells(int y, const Cell* c, int n) {
    int cw = (W - 2 * MARGIN) / n;
    for (int i = 0; i < n; i++) {
        int x = MARGIN + i * cw;
        text(ellipsize(c[i].label, cw - 8, SMALL), x, y, SMALL, DARK);
        text(ellipsize(c[i].value, cw - 8, FONT_BODY, true), x, y + 30, FONT_BODY, BLACK, true);
        if (!c[i].hint.empty()) text(ellipsize(c[i].hint, cw - 8, SMALL), x, y + 62, SMALL, DARK);
    }
}

void GameShell::row(int& y, const std::string& label, const std::string& value, bool strong) {
    float size = strong ? FONT_BODY + 4 : SMALL;
    text(label, MARGIN, y, size, strong ? BLACK : INK, strong);
    textRight(value, W - MARGIN, y, size, BLACK, true);
    if (!strong) hRule(y + 40);
    y += strong ? 56 : 50;
}

int GameShell::lines(int y, const std::vector<std::string>& text, int maxY, float size) {
    int lh = lineHeight(size) + 5;
    for (size_t i = 0; i < text.size(); i++) {
        int room = (maxY - y) / lh;
        if (room <= 0) break;
        y = textWrapped(text[i], MARGIN, y, W - 2 * MARGIN, size, INK, room, 5) + 8;
    }
    return y;
}
