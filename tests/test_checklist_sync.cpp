#include "sync/SyncStore.h"

#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sys/stat.h>
#include <unistd.h>

int main() {
    using namespace SyncStore;
    assert(habitDue("daily", 0, 0, 0, 0, 20261105));
    assert(!habitDue("daily", 0, 0, 0, 20261106, 20261105));
    assert(habitDue("weekly", 1 << 4, 0, 0, 0, 20261105));
    assert(!habitDue("weekly", 1 << 4, 0, 0, 0, 20261106));
    assert(habitDue("weekly", 1, 0, 0, 0, 20261108));
    assert(habitDue("monthly", 0, 29, 0, 0, 20280229));
    assert(habitDue("yearly", 0, 0, 229, 0, 20280229));
    assert(!habitDue("yearly", 0, 0, 229, 0, 20280301));

    char base[] = "/tmp/ner-checklist-XXXXXX";
    assert(mkdtemp(base));
    assert(chdir(base) == 0);
    assert(mkdir("data", 0700) == 0);
    {
        std::ofstream todos("data/todos.jsonl");
        todos << R"({"k":"meta","checklists":true,"historyFrom":20261023})" << '\n'
              << R"({"k":"item","id":"t","src":"nt","title":"Shop"})" << '\n'
              << R"({"k":"habit","id":"h","src":"nt","repeat":"daily","completedDays":[20261104]})" << '\n'
              << R"({"k":"check","id":"t","item":"x","title":"Milk","done":false})" << '\n';
    }
    TodoStore store;
    assert(store.load());
    assert(store.checklist(0).size() == 1);
    assert(store.checklist(0)[0].title == "Milk");
    assert(store.habitState(1, 20261104).done);
    assert(store.saveCheck(1, "", 20261104, false));
    assert(store.saveCheck(0, "x", 0, true));
    assert(store.load());
    assert(store.checklist(0)[0].done && store.checklist(0)[0].pending);
    assert(!store.habitState(1, 20261104).done && store.habitState(1, 20261104).pending);
    assert(!store.habitState(1, 20261105).done && !store.habitState(1, 20261105).pending);

    assert(dropChecklistChangesUpTo(1));
    assert(store.load());
    assert(store.habitState(1, 20261104).done && !store.habitState(1, 20261104).pending);
    assert(store.checklist(0)[0].pending);
    assert(dropChecklistChangesUpTo(2));
    assert(store.saveCheck(1, "", 20261105, true));
    assert(dropChecklistChangesUpTo(2)); // A repeated acknowledgement must not drop the new change.
    assert(store.load());
    assert(store.habitState(1, 20261105).done && store.habitState(1, 20261105).pending);
    assert(!store.checklist(0)[0].pending);

    assert(std::remove("data/todos.jsonl") == 0);
    assert(std::remove("data/checklist_changes.jsonl") == 0);
    assert(rmdir("data") == 0);
    assert(chdir("/") == 0);
    assert(rmdir(base) == 0);
    std::puts("Checklist sync regression checks passed");
}
