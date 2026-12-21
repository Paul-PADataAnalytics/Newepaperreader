#pragma once

#include "Application.h"
#include "sync/SyncStore.h"
#include "ui/TextEditor.h"
#include <string>
#include <vector>

// Two launcher views of the same offline sync data: Todos and Daily.
class TodoApp : public Application {
public:
    explicit TodoApp(bool daily = false) : m_daily(daily), m_showDone(daily) {}
    void onCreate() override;
    void onDestroy() override {}
    void draw() override;
    void handleTouch(int x, int y) override;
    void update() override;
    uint32_t msUntilUpdate() const override;
    bool onBack() override;
    void onBeforeSleep() override;

    bool wantsQueuedTaps() const override { return m_mode == MODE_EDIT; }
    void onInputBatchEnd() override;

private:
    enum Mode { MODE_LIST, MODE_DETAIL, MODE_EDIT, MODE_CHECKLIST };
    enum Filter { FILTER_ALL = 0, FILTER_NOOT, FILTER_GOOGLE };
    struct DisplayRow {
        bool section;
        size_t item;
        std::string label;
        int h;
    };
    struct DetailRow {
        enum Kind : uint8_t { SECTION = 0, SUBTASK, NOTE };
        Kind kind;
        size_t subtask;
        std::string text;
        bool checked;
        bool sectionKeepWithNext;
        int h;
    };

    SyncStore::TodoStore m_store;
    uint32_t m_storeRev = 0;
    Mode m_mode = MODE_LIST;
    Filter m_filter = FILTER_ALL;
    const bool m_daily;
    bool m_showDone;
    int m_today = 0;
    int m_day = 0;
    int m_page = 0;
    std::vector<DisplayRow> m_rows;
    std::vector<std::pair<size_t, size_t>> m_pages; // [first, end) into m_rows

    // Detail
    size_t m_item = 0;
    std::string m_itemKey; // src:id, to find the item again after a sync
    int m_detailPage = 0;
    int m_detailTop = 0;
    int m_notesTop = 0;
    std::vector<DetailRow> m_detailRows;
    std::vector<std::pair<size_t, size_t>> m_detailPages;
    int m_checkPage = 0;
    std::string m_saveError;

    TextEditor m_editor;
    uint32_t m_lastRevCheck = 0;

    void reload();
    void buildRows();
    void drawList();
    void drawDetail();
    void drawChecklist();
    void prepareDetail();
    int firstDay() const;
    std::string actionLabel() const;
    void openDetail(size_t item);
};
