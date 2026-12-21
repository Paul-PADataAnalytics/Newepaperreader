#include "SyncStore.h"
#include "reader/AppStorage.h"
#include <ArduinoJson.h>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#ifndef NATIVE_TESTING
#include <Arduino.h>
#endif

namespace SyncStore {

namespace {

const char* kTodosPath = "/data/todos.jsonl";
const char* kCalendarPath = "/data/calendar.jsonl";
const char* kEditsPath = "/data/todo_edits.jsonl";
const char* kChecksPath = "/data/checklist_changes.jsonl";
const char* kChecksBackup = "/data/.checklist_changes.bak";

uint32_t s_todosRev = 1;
uint32_t s_calendarRev = 1;

std::string fsPath(const char* sdPath) {
    return AppStorage::toVfsPath(AppStorage::toRuntimePath(sdPath));
}

char* allocBig(size_t n) {
#ifndef NATIVE_TESTING
    char* p = (char*)ps_malloc(n);
    if (p) return p;
#endif
    return (char*)malloc(n);
}

// Reads a whole file into a fresh (PSRAM) buffer, NUL-terminated.
bool loadFile(const char* sdPath, char*& buf, size_t& len) {
    buf = nullptr;
    len = 0;
    FILE* f = fopen(fsPath(sdPath).c_str(), "rb");
    if (!f) return false;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size <= 0) {
        fclose(f);
        return false;
    }
    buf = allocBig((size_t)size + 1);
    if (!buf) {
        fclose(f);
        return false;
    }
    len = fread(buf, 1, (size_t)size, f);
    buf[len] = 0;
    fclose(f);
    return len > 0;
}

// Calls fn(offset, length) for every non-empty line.
template <typename Fn>
void forEachLine(const char* buf, size_t len, Fn fn) {
    size_t start = 0;
    while (start < len) {
        const char* nl = (const char*)memchr(buf + start, '\n', len - start);
        size_t end = nl ? (size_t)(nl - buf) : len;
        size_t lineLen = end - start;
        if (lineLen > 0 && buf[end - 1] == '\r') lineLen--;
        if (lineLen > 0) fn(start, lineLen);
        start = end + 1;
    }
}

bool parseLine(const char* buf, uint32_t off, uint32_t len, JsonDocument& doc) {
    // const input: ArduinoJson copies strings instead of editing the buffer.
    return !deserializeJson(doc, (const char*)(buf + off), (size_t)len);
}

std::string editKey(const std::string& src, const std::string& id) { return src + ":" + id; }

const char* kMonths[] = {"January", "February", "March", "April", "May", "June", "July",
                         "August", "September", "October", "November", "December"};
const char* kDays[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};

} // namespace

uint32_t todosRevision() { return s_todosRev; }
uint32_t calendarRevision() { return s_calendarRev; }
void bumpTodos() { s_todosRev++; }
void bumpCalendar() { s_calendarRev++; }

// ---------------------------------------------------------------------------
// Dates
// ---------------------------------------------------------------------------

int dayKey(time_t t) {
    struct tm tmv;
    localtime_r(&t, &tmv);
    return (tmv.tm_year + 1900) * 10000 + (tmv.tm_mon + 1) * 100 + tmv.tm_mday;
}

static struct tm tmForKey(int key, int hour) {
    struct tm tmv;
    memset(&tmv, 0, sizeof(tmv));
    tmv.tm_year = key / 10000 - 1900;
    tmv.tm_mon = (key / 100) % 100 - 1;
    tmv.tm_mday = key % 100;
    tmv.tm_hour = hour;
    tmv.tm_isdst = -1;
    return tmv;
}

time_t dayStart(int key) {
    struct tm tmv = tmForKey(key, 0);
    return mktime(&tmv);
}

int addDays(int key, int days) {
    struct tm tmv = tmForKey(key, 12);
    tmv.tm_mday += days;
    time_t t = mktime(&tmv);
    return dayKey(t);
}

int weekday(int key) {
    struct tm tmv = tmForKey(key, 12);
    mktime(&tmv);
    return tmv.tm_wday;
}

int todayKey() { return dayKey(time(nullptr)); }

bool clockValid() { return time(nullptr) > 1600000000; }

std::string dayLabel(int key, bool longForm, bool relative) {
    if (relative && clockValid()) {
        int today = todayKey();
        if (key == today) return "Today";
        if (key == addDays(today, 1)) return "Tomorrow";
        if (key == addDays(today, -1)) return "Yesterday";
    }
    int wd = weekday(key);
    int mon = (key / 100) % 100 - 1;
    if (mon < 0 || mon > 11) return "";
    char buf[48];
    if (longForm) {
        snprintf(buf, sizeof(buf), "%s %d %s", kDays[wd], key % 100, kMonths[mon]);
    } else {
        snprintf(buf, sizeof(buf), "%.3s %d %.3s", kDays[wd], key % 100, kMonths[mon]);
    }
    return buf;
}

std::string timeLabel(time_t t) {
    struct tm tmv;
    localtime_r(&t, &tmv);
    char buf[16];
    snprintf(buf, sizeof(buf), "%d:%02d", tmv.tm_hour, tmv.tm_min);
    return buf;
}

int isoDayKey(const std::string& iso) {
    int y = 0, m = 0, d = 0;
    if (iso.size() < 10 || sscanf(iso.c_str(), "%d-%d-%d", &y, &m, &d) != 3) return 0;
    if (y < 1970 || m < 1 || m > 12 || d < 1 || d > 31) return 0;
    return y * 10000 + m * 100 + d;
}

std::string dueLabel(const std::string& iso) {
    int key = isoDayKey(iso);
    if (!key) return "";
    if (clockValid()) {
        int today = todayKey();
        if (key == today) return "Today";
        if (key == addDays(today, 1)) return "Tomorrow";
        if (key < today) return "Overdue " + std::to_string(key % 100) + " " + std::string(kMonths[(key / 100) % 100 - 1]).substr(0, 3);
    }
    return std::to_string(key % 100) + " " + std::string(kMonths[(key / 100) % 100 - 1]).substr(0, 3);
}

std::string stampLabel(uint32_t epoch) {
    if (!epoch) return "never";
    time_t t = (time_t)epoch;
    int key = dayKey(t);
    return std::to_string(key % 100) + " " + std::string(kMonths[(key / 100) % 100 - 1]).substr(0, 3) + " " +
           timeLabel(t);
}

// ---------------------------------------------------------------------------
// Edits
// ---------------------------------------------------------------------------

const char* todoEditsPath() { return kEditsPath; }
const char* checklistChangesPath() { return kChecksPath; }

bool readSmallFile(const char* sdPath, std::string& out) {
    out.clear();
    FILE* f = fopen(fsPath(sdPath).c_str(), "rb");
    if (!f) return false;
    char buf[512];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) out.append(buf, n);
    fclose(f);
    return true;
}

static bool writeSmallFile(const char* sdPath, const std::string& data) {
    FILE* f = fopen(fsPath(sdPath).c_str(), "wb");
    if (!f) return false;
    bool ok = fwrite(data.data(), 1, data.size(), f) == data.size();
    return fclose(f) == 0 && ok;
}

std::map<std::string, PendingTodoEdit> loadTodoEdits() {
    std::map<std::string, PendingTodoEdit> edits;
    std::string data;
    if (!readSmallFile(kEditsPath, data)) return edits;
    forEachLine(data.data(), data.size(), [&](size_t off, size_t len) {
        JsonDocument doc;
        if (!parseLine(data.data(), (uint32_t)off, (uint32_t)len, doc)) return;
        std::string src = doc["src"] | "";
        std::string id = doc["id"] | "";
        if (src.empty() || id.empty()) return;
        PendingTodoEdit edit;
        edit.notesChanged = doc["nup"] | true;
        edit.notes = doc["notes"] | "";
        JsonArray subtasks = doc["subs"].as<JsonArray>();
        if (!subtasks.isNull()) {
            edit.hasSubtasks = true;
            for (JsonVariantConst value : subtasks) {
                JsonArrayConst item = value.as<JsonArrayConst>();
                if (item.size() < 3) continue;
                TodoDetail::Subtask sub;
                sub.id = item[0] | "";
                sub.value = item[1] | "";
                sub.checked = item[2] | false;
                sub.order = item[3] | 0;
                edit.subtasks.push_back(sub);
            }
        }
        edits[editKey(src, id)] = edit;
    });
    return edits;
}

bool appendTodoEdit(const std::string& src, const std::string& id,
                    const TodoDetail& detail, bool notesChanged) {
    uint32_t seq = 0;
    std::string data;
    if (readSmallFile(kEditsPath, data)) {
        forEachLine(data.data(), data.size(), [&](size_t off, size_t len) {
            JsonDocument doc;
            if (!parseLine(data.data(), (uint32_t)off, (uint32_t)len, doc)) return;
            uint32_t s = doc["seq"] | 0;
            if (s > seq) seq = s;
        });
    }
    JsonDocument doc;
    doc["seq"] = seq + 1;
    doc["src"] = src;
    doc["id"] = id;
    doc["nup"] = notesChanged;
    if (notesChanged) doc["notes"] = detail.notes;
    if (!detail.subtasks.empty()) {
        JsonArray subtasks = doc["subs"].to<JsonArray>();
        for (const auto& sub : detail.subtasks) {
            JsonArray item = subtasks.add<JsonArray>();
            item.add(sub.id);
            item.add(sub.value);
            item.add(sub.checked);
            item.add(sub.order);
        }
    }
    doc["ts"] = (uint32_t)time(nullptr);
    std::string line;
    serializeJson(doc, line);
    line += '\n';
    if (!data.empty() && data.back() != '\n') line.insert(0, "\n");
    FILE* f = fopen(fsPath(kEditsPath).c_str(), "ab");
    if (!f) return false;
    bool ok = fwrite(line.data(), 1, line.size(), f) == line.size();
    fclose(f);
    return ok;
}

int dropTodoEditsUpTo(uint32_t upTo) {
    std::string data;
    if (!readSmallFile(kEditsPath, data)) return 0;
    std::string kept;
    int remaining = 0;
    forEachLine(data.data(), data.size(), [&](size_t off, size_t len) {
        JsonDocument doc;
        if (!parseLine(data.data(), (uint32_t)off, (uint32_t)len, doc)) return;
        uint32_t s = doc["seq"] | 0;
        if (s <= upTo) return;
        kept.append(data, off, len);
        kept += '\n';
        remaining++;
    });
    if (remaining == 0) {
        remove(fsPath(kEditsPath).c_str());
    } else {
        writeSmallFile(kEditsPath, kept);
    }
    return remaining;
}

bool readChecklistChanges(std::string& out) {
    return readSmallFile(kChecksPath, out) || readSmallFile(kChecksBackup, out);
}

static bool replaceChecklistChanges(const std::string& data, bool hadQueue) {
    const char* temp = "/data/.checklist_changes.part";
    if (!writeSmallFile(temp, data)) return false;
    const auto path = fsPath(kChecksPath);
    const auto backup = fsPath(kChecksBackup);
    // FAT may not replace a destination on rename. Keep a recoverable copy
    // until the new queue is in place, even across a power loss.
    if (hadQueue) {
        remove(backup.c_str());
        if (rename(path.c_str(), backup.c_str()) != 0) return false;
    }
    if (rename(fsPath(temp).c_str(), path.c_str()) != 0) return false;
    remove(backup.c_str());
    return true;
}

static bool appendChecklistChange(const std::string& id, const std::string& item, int day, bool done) {
    std::string data;
    uint32_t seq = 0;
    const bool hadQueue = readSmallFile(kChecksPath, data);
    if (!hadQueue) readSmallFile(kChecksBackup, data);
    forEachLine(data.data(), data.size(), [&](size_t off, size_t len) {
        JsonDocument doc;
        if (parseLine(data.data(), off, len, doc)) seq = std::max(seq, doc["seq"] | 0u);
    });
    if (seq == UINT32_MAX) return false;
    JsonDocument doc;
    doc["seq"] = seq + 1;
    doc["id"] = id;
    if (item.empty()) doc["day"] = day;
    else doc["item"] = item;
    doc["done"] = done;
    std::string line;
    serializeJson(doc, line);
    if (!data.empty() && data.back() != '\n') data += '\n';
    data += line;
    data += '\n';
    return replaceChecklistChanges(data, hadQueue);
}

bool dropChecklistChangesUpTo(uint32_t upTo) {
    if (upTo == 0) return false;
    std::string data;
    const bool hadQueue = readSmallFile(kChecksPath, data);
    if (!hadQueue && !readSmallFile(kChecksBackup, data)) return false;
    std::string kept = "{\"k\":\"ack\",\"seq\":" + std::to_string(upTo) + "}\n";
    uint32_t newest = 0;
    uint32_t previousAck = 0;
    bool valid = true;
    forEachLine(data.data(), data.size(), [&](size_t off, size_t len) {
        JsonDocument doc;
        if (!parseLine(data.data(), off, len, doc) || !doc["seq"].is<uint32_t>()) {
            valid = false;
            return;
        }
        uint32_t seq = doc["seq"].as<uint32_t>();
        newest = std::max(newest, seq);
        if (std::string(doc["k"] | "") == "ack") previousAck = seq;
        else if (seq > upTo) {
            kept.append(data, off, len);
            kept += '\n';
        }
    });
    if (!valid || upTo > newest) return false;
    if (upTo <= previousAck) return true;
    return replaceChecklistChanges(kept, hadQueue);
}

bool habitDue(const std::string& frequency, int weekdays, int monthDay, int yearDay,
              int startDay, int day) {
    if (day <= 0 || (startDay > 0 && day < startDay)) return false;
    if (frequency == "daily") return true;
    if (frequency == "weekly") return (weekdays & (1 << weekday(day))) != 0;
    if (frequency == "monthly") return monthDay == day % 100;
    if (frequency == "yearly") return yearDay == day % 10000;
    return false;
}

// ---------------------------------------------------------------------------
// Todos
// ---------------------------------------------------------------------------

TodoStore::~TodoStore() { release(); }

void TodoStore::release() {
    free(m_buf);
    m_buf = nullptr;
    m_len = 0;
    m_items.clear();
    m_checkRows.clear();
    m_changes.clear();
    m_checklists = false;
    m_historyFrom = 0;
    m_syncedAt = 0;
}

bool TodoStore::load() {
    release();
    m_edits = loadTodoEdits();
    std::string changes;
    if (readChecklistChanges(changes)) {
        forEachLine(changes.data(), changes.size(), [&](size_t off, size_t len) {
            JsonDocument doc;
            if (!parseLine(changes.data(), off, len, doc) || !doc["done"].is<bool>()) return;
            std::string id = doc["id"] | "";
            if (!id.empty()) m_changes[{id, doc["item"] | "", doc["day"] | 0}] = doc["done"].as<bool>();
        });
    }
    if (!loadFile(kTodosPath, m_buf, m_len)) return false;
    forEachLine(m_buf, m_len, [&](size_t off, size_t len) {
        JsonDocument doc;
        if (!parseLine(m_buf, (uint32_t)off, (uint32_t)len, doc)) return;
        std::string k = doc["k"] | "";
        if (k == "meta") {
            m_syncedAt = doc["ts"] | 0;
            m_checklists = doc["checklists"] | false;
            m_historyFrom = doc["historyFrom"] | 0;
        } else if (k == "item" || k == "habit") {
            Item it;
            it.off = (uint32_t)off;
            it.len = (uint32_t)len;
            it.done = doc["done"] | false;
            it.google = std::string(doc["src"] | "") == "gt";
            it.habit = k == "habit";
            m_items.push_back(it);
        } else if (k == "check") {
            m_checkRows[doc["id"] | ""].emplace_back(off, len);
        }
    });
    return !m_items.empty();
}

bool TodoStore::habitDueOn(size_t i, int day) const {
    if (i >= m_items.size() || !habit(i)) return false;
    JsonDocument doc;
    if (!parseLine(m_buf, m_items[i].off, m_items[i].len, doc)) return false;
    return habitDue(doc["repeat"] | "", doc["weekdays"] | 0, doc["monthDay"] | 0,
                    doc["yearDay"] | 0, doc["startDay"] | 0, day);
}

ChecklistItem TodoStore::habitState(size_t i, int day) const {
    ChecklistItem item;
    if (i >= m_items.size() || !habit(i)) return item;
    JsonDocument doc;
    if (!parseLine(m_buf, m_items[i].off, m_items[i].len, doc)) return item;
    item.id = doc["id"] | "";
    const auto change = m_changes.find({item.id, "", day});
    if (change != m_changes.end()) {
        item.done = change->second;
        item.pending = true;
    } else {
        for (int completed : doc["completedDays"].as<JsonArrayConst>()) {
            if (completed == day) item.done = true;
        }
    }
    return item;
}

bool TodoStore::hasChecklist(size_t i) const {
    return i < m_items.size() && !google(i) && m_checkRows.count(field(i, "id")) != 0;
}

std::vector<ChecklistItem> TodoStore::checklist(size_t i) const {
    std::vector<ChecklistItem> items;
    if (i >= m_items.size() || google(i)) return items;
    const auto id = field(i, "id");
    const auto rows = m_checkRows.find(id);
    if (rows == m_checkRows.end()) return items;
    for (const auto& row : rows->second) {
        JsonDocument doc;
        if (!parseLine(m_buf, row.first, row.second, doc)) continue;
        ChecklistItem item;
        item.id = doc["item"] | "";
        item.title = doc["title"] | "";
        item.done = doc["done"] | false;
        if (item.id.empty()) continue;
        const auto change = m_changes.find({id, item.id, 0});
        if (change != m_changes.end()) {
            item.done = change->second;
            item.pending = true;
        }
        items.push_back(std::move(item));
    }
    return items;
}

bool TodoStore::saveCheck(size_t i, const std::string& item, int day, bool done) {
    if (i >= m_items.size() || google(i) || !supportsChecklists()) return false;
    if (item.empty() && !habitDueOn(i, day)) return false;
    const auto id = field(i, "id");
    if (id.empty() || !appendChecklistChange(id, item, day, done)) return false;
    m_changes[{id, item, day}] = done;
    return true;
}

std::string TodoStore::field(size_t i, const char* key) const {
    if (i >= m_items.size()) return "";
    JsonDocument doc;
    if (!parseLine(m_buf, m_items[i].off, m_items[i].len, doc)) return "";
    return doc[key] | "";
}

bool TodoStore::hasLocalEdit(size_t i) const {
    if (m_edits.empty() || i >= m_items.size()) return false;
    JsonDocument doc;
    if (!parseLine(m_buf, m_items[i].off, m_items[i].len, doc)) return false;
    return m_edits.count(editKey(doc["src"] | "", doc["id"] | "")) > 0;
}

TodoDetail TodoStore::detail(size_t i) const {
    TodoDetail d;
    if (i >= m_items.size()) return d;
    JsonDocument doc;
    if (!parseLine(m_buf, m_items[i].off, m_items[i].len, doc)) return d;
    d.src = doc["src"] | "";
    d.id = doc["id"] | "";
    d.list = doc["list"] | "";
    d.title = doc["title"] | "";
    d.due = doc["due"] | "";
    d.pri = doc["pri"] | "";
    d.notes = doc["notes"] | "";
    d.done = doc["done"] | false;
    d.notesReadOnly = doc["ro"] | false;
    d.subtasksReadOnly = doc["sro"] | false;
    JsonArray subtasks = doc["subs"].as<JsonArray>();
    if (!subtasks.isNull()) {
        for (JsonVariantConst value : subtasks) {
            JsonArrayConst item = value.as<JsonArrayConst>();
            if (item.size() < 3) continue;
            TodoDetail::Subtask sub;
            sub.id = item[0] | "";
            sub.value = item[1] | "";
            sub.checked = item[2] | false;
            sub.order = item[3] | 0;
            d.subtasks.push_back(sub);
        }
        std::stable_sort(d.subtasks.begin(), d.subtasks.end(),
                         [](const TodoDetail::Subtask& a, const TodoDetail::Subtask& b) {
                             return a.order < b.order;
                         });
    }
    auto e = m_edits.find(editKey(d.src, d.id));
    if (e != m_edits.end()) {
        if (e->second.notesChanged) d.notes = e->second.notes;
        if (e->second.hasSubtasks) d.subtasks = e->second.subtasks;
        d.editedLocally = true;
    }
    return d;
}

bool TodoStore::saveNotes(size_t i, const std::string& notes) {
    TodoDetail d = detail(i);
    if (!d.editableNotes() || d.id.empty()) return false;
    d.notes = notes;
    if (!appendTodoEdit(d.src, d.id, d, true)) return false;
    PendingTodoEdit& edit = m_edits[editKey(d.src, d.id)];
    edit.notesChanged = true;
    edit.notes = notes;
    edit.hasSubtasks = !d.subtasks.empty();
    edit.subtasks = d.subtasks;
    return true;
}

bool TodoStore::setSubtaskChecked(size_t i, size_t subtask, bool checked) {
    TodoDetail d = detail(i);
    if (!d.editableSubtasks() || d.id.empty() || subtask >= d.subtasks.size()) return false;
    d.subtasks[subtask].checked = checked;
    const std::string key = editKey(d.src, d.id);
    auto existing = m_edits.find(key);
    const bool notesChanged = existing != m_edits.end() && existing->second.notesChanged;
    if (!appendTodoEdit(d.src, d.id, d, notesChanged)) return false;
    PendingTodoEdit& edit = m_edits[key];
    edit.notesChanged = notesChanged;
    if (notesChanged) edit.notes = d.notes;
    edit.hasSubtasks = true;
    edit.subtasks = d.subtasks;
    return true;
}

// ---------------------------------------------------------------------------
// Calendar
// ---------------------------------------------------------------------------

CalendarStore::~CalendarStore() { release(); }

void CalendarStore::release() {
    free(m_buf);
    m_buf = nullptr;
    m_len = 0;
    m_events.clear();
    m_syncedAt = 0;
}

bool CalendarStore::load() {
    release();
    if (!loadFile(kCalendarPath, m_buf, m_len)) return false;
    forEachLine(m_buf, m_len, [&](size_t off, size_t len) {
        JsonDocument doc;
        if (!parseLine(m_buf, (uint32_t)off, (uint32_t)len, doc)) return;
        std::string k = doc["k"] | "";
        if (k == "meta") {
            m_syncedAt = doc["ts"] | 0;
            return;
        }
        if (k != "ev") return;
        Ev ev;
        ev.off = (uint32_t)off;
        ev.len = (uint32_t)len;
        ev.allDay = doc["allDay"] | false;
        if (ev.allDay) {
            ev.firstDay = doc["day"] | 0;
            ev.lastDay = doc["endDay"] | ev.firstDay;
            if (ev.firstDay < 19700101) return;
            if (ev.lastDay < ev.firstDay) ev.lastDay = ev.firstDay;
            ev.sortKey = (int64_t)dayStart(ev.firstDay);
        } else {
            int64_t start = (int64_t)(doc["start"] | 0u);
            int64_t end = (int64_t)(doc["end"] | (uint32_t)start);
            if (start <= 0) return;
            if (end < start) end = start;
            ev.sortKey = start;
            ev.firstDay = dayKey((time_t)start);
            // An event ending exactly at midnight doesn't spill into that day.
            ev.lastDay = end > start ? dayKey((time_t)(end - 1)) : ev.firstDay;
        }
        m_events.push_back(ev);
    });
    std::stable_sort(m_events.begin(), m_events.end(),
                     [](const Ev& a, const Ev& b) { return a.sortKey < b.sortKey; });
    return !m_events.empty();
}

std::vector<size_t> CalendarStore::eventsOn(int key) const {
    std::vector<size_t> out;
    for (size_t i = 0; i < m_events.size(); i++) {
        if (m_events[i].firstDay <= key && m_events[i].lastDay >= key && m_events[i].allDay) out.push_back(i);
    }
    for (size_t i = 0; i < m_events.size(); i++) {
        if (m_events[i].firstDay <= key && m_events[i].lastDay >= key && !m_events[i].allDay) out.push_back(i);
    }
    return out;
}

bool CalendarStore::hasEventsOn(int key) const {
    for (const auto& e : m_events) {
        if (e.firstDay <= key && e.lastDay >= key) return true;
    }
    return false;
}

int CalendarStore::nextDayWithEvents(int fromDay, int maxDays) const {
    int best = 0;
    for (const auto& e : m_events) {
        if (e.lastDay < fromDay) continue;
        int d = e.firstDay < fromDay ? fromDay : e.firstDay;
        if (!best || d < best) best = d;
    }
    if (best && best > addDays(fromDay, maxDays)) return 0;
    return best;
}

CalDetail CalendarStore::detail(size_t i) const {
    CalDetail d;
    if (i >= m_events.size()) return d;
    JsonDocument doc;
    if (!parseLine(m_buf, m_events[i].off, m_events[i].len, doc)) return d;
    d.title = doc["title"] | "";
    if (d.title.empty()) d.title = "(No title)";
    d.cal = doc["cal"] | "";
    d.loc = doc["loc"] | "";
    d.desc = doc["desc"] | "";
    d.allDay = m_events[i].allDay;
    d.day = m_events[i].firstDay;
    d.endDay = m_events[i].lastDay;
    if (!d.allDay) {
        d.start = (time_t)(doc["start"] | 0u);
        d.end = (time_t)(doc["end"] | (uint32_t)d.start);
    }
    return d;
}

} // namespace SyncStore
