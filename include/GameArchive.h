#pragma once

// Saved-game files for the games built on GameShell: a tag line, then one
// value per line. The same visitor reads and writes, so each game lists its
// fields once:
//
//     template <class A> void io(A& a) { a(day); a(stores); a.ranged(phase, 0, 3); }
//
// Header-only and free of drawing code, so tools/test_game_models.cpp can
// round-trip the models on the host.

#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

class GameArchive {
public:
    GameArchive(FILE* f, bool writing) : m_f(f), m_writing(writing), m_ok(f != nullptr) {}

    bool writing() const { return m_writing; }
    bool ok() const { return m_ok; }
    void fail() { m_ok = false; }

    // Writes the tag, or checks that the file starts with it.
    void tag(const std::string& t) {
        if (m_writing) {
            put(t);
        } else {
            std::string s;
            if (!get(s) || s != t) m_ok = false;
        }
    }

    void operator()(int& v) {
        if (m_writing) {
            put(std::to_string(v));
            return;
        }
        std::string s;
        if (!get(s)) return;
        char* end = nullptr;
        long n = strtol(s.c_str(), &end, 10);
        if (end == s.c_str() || *end != '\0') m_ok = false;
        else v = (int)n;
    }
    void operator()(bool& v) {
        int n = v ? 1 : 0;
        ranged(n, 0, 1);
        if (m_ok) v = n != 0;
    }
    void operator()(uint8_t& v) {
        int n = v;
        ranged(n, 0, 255);
        if (m_ok) v = (uint8_t)n;
    }
    void operator()(int8_t& v) {
        int n = v;
        ranged(n, -128, 127);
        if (m_ok) v = (int8_t)n;
    }
    void operator()(uint32_t& v) {
        if (m_writing) {
            put(std::to_string(v));
            return;
        }
        std::string s;
        if (!get(s)) return;
        char* end = nullptr;
        unsigned long n = strtoul(s.c_str(), &end, 10);
        if (end == s.c_str() || *end != '\0') m_ok = false;
        else v = (uint32_t)n;
    }
    void operator()(float& v) {
        if (m_writing) {
            char buf[32];
            snprintf(buf, sizeof(buf), "%.9g", (double)v);
            put(buf);
            return;
        }
        std::string s;
        if (!get(s)) return;
        char* end = nullptr;
        double d = strtod(s.c_str(), &end);
        // No NaN, no infinities, nothing absurd.
        if (end == s.c_str() || *end != '\0' || !(d > -1e9 && d < 1e9)) m_ok = false;
        else v = (float)d;
    }
    void operator()(std::string& s) {
        if (m_writing) {
            std::string flat = s;
            for (size_t i = 0; i < flat.size(); i++)
                if (flat[i] == '\n' || flat[i] == '\r') flat[i] = ' ';
            put(flat);
        } else {
            get(s);
        }
    }
    void operator()(std::vector<std::string>& v) {
        int n = (int)v.size();
        ranged(n, 0, 64);
        if (!m_ok) return;
        if (!m_writing) v.assign((size_t)n, std::string());
        for (int i = 0; i < n && m_ok; i++) (*this)(v[(size_t)i]);
    }
    template <typename T, size_t N>
    void operator()(T (&a)[N]) {
        for (size_t i = 0; i < N; i++) (*this)(a[i]);
    }

    // An int that must lie in [lo, hi] (indices, enums, counts): reading
    // anything else fails the load rather than letting it index an array.
    // Writing clamps, so that a counter that has run past its range can
    // never leave a file behind that will not load again.
    void ranged(int& v, int lo, int hi) {
        if (m_writing) {
            int n = v < lo ? lo : (v > hi ? hi : v);
            (*this)(n);
            return;
        }
        int n = v;
        (*this)(n);
        if (!m_ok) return;
        if (n < lo || n > hi) m_ok = false;
        else v = n;
    }

private:
    FILE* m_f;
    bool m_writing;
    bool m_ok;

    void put(const std::string& s) {
        if (!m_ok) return;
        if (fputs(s.c_str(), m_f) < 0 || fputc('\n', m_f) == EOF) m_ok = false;
    }
    bool get(std::string& out) {
        out.clear();
        if (!m_ok) return false;
        char buf[128];
        bool any = false;
        while (fgets(buf, sizeof(buf), m_f)) {
            any = true;
            size_t n = strlen(buf);
            if (n && buf[n - 1] == '\n') {
                out.append(buf, n - 1);
                if (!out.empty() && out[out.size() - 1] == '\r') out.erase(out.size() - 1);
                return true;
            }
            out.append(buf, n);
            if (out.size() > 4096) break;
        }
        if (!any || out.size() > 4096) m_ok = false;
        return m_ok;
    }
};
