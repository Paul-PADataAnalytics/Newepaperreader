#pragma once

// Internal to the rich-text converter: parsed CSS declarations and the
// element description used for selector matching.

#include "reader/RichText.h"
#include <map>
#include <string>
#include <vector>

namespace Rich {

enum class Unit : uint8_t { NONE, EM, REM, PX, PT, PERCENT, EX, AUTO };

struct Length {
    float value = 0.0f;
    Unit unit = Unit::NONE;
};

enum class Display : uint8_t { INLINE, BLOCK, NONE, LIST_ITEM, TABLE_ROW, TABLE_CELL };
enum class ListStyle : uint8_t { DISC, CIRCLE, SQUARE, DECIMAL, LOWER_ALPHA, UPPER_ALPHA, LOWER_ROMAN, UPPER_ROMAN, NONE };
enum class Transform : uint8_t { NONE, UPPER, LOWER, CAPITALIZE };
enum class VAlign : uint8_t { BASELINE, SUPER, SUB };
enum class WhiteSpace : uint8_t { NORMAL, PRE, PRE_LINE };

// Declared values of one rule (or of the cascade for one element). `set`
// has one bit per property present.
struct Declarations {
    enum Property : uint32_t {
        P_ITALIC = 1u << 0,
        P_BOLD = 1u << 1,
        P_ALIGN = 1u << 2,
        P_INDENT = 1u << 3,
        P_MARGIN_LEFT = 1u << 4,
        P_MARGIN_RIGHT = 1u << 5,
        P_MARGIN_TOP = 1u << 6,
        P_MARGIN_BOTTOM = 1u << 7,
        P_PADDING_LEFT = 1u << 8,
        P_PADDING_RIGHT = 1u << 9,
        P_PADDING_TOP = 1u << 10,
        P_PADDING_BOTTOM = 1u << 11,
        P_DISPLAY = 1u << 12,
        P_BREAK_BEFORE = 1u << 13,
        P_BREAK_AFTER = 1u << 14,
        P_SMALL_CAPS = 1u << 15,
        P_VALIGN = 1u << 16,
        P_DECORATION = 1u << 17,
        P_TRANSFORM = 1u << 18,
        P_FONT_SIZE = 1u << 19,
        P_WHITE_SPACE = 1u << 20,
        P_LIST_STYLE = 1u << 21,
    };
    uint32_t set = 0;
    bool italic = false;
    bool bold = false;
    Align align = Align::LEFT;
    Length indent, marginLeft, marginRight, marginTop, marginBottom;
    Length paddingLeft, paddingRight, paddingTop, paddingBottom;
    Display display = Display::INLINE;
    bool breakBefore = false;
    bool breakAfter = false;
    bool smallCaps = false;
    VAlign valign = VAlign::BASELINE;
    uint8_t decoration = 0; // STYLE_UNDERLINE | STYLE_STRIKE
    Transform transform = Transform::NONE;
    Length fontSize;        // unit NONE + value = keyword factor (see css)
    bool fontSizeRelativeKeyword = false; // smaller/larger: multiply parent
    WhiteSpace whiteSpace = WhiteSpace::NORMAL;
    ListStyle listStyle = ListStyle::DISC;

    bool has(Property p) const { return (set & p) != 0; }
    // Copies every property `other` sets.
    void merge(const Declarations& other);
};

// Parses "prop: value; prop: value" (a style attribute or rule body).
void parseDeclarations(const char* text, size_t len, Declarations& out);

struct ElementInfo {
    std::string tag; // lower case, namespace prefix removed
    std::string id;
    std::vector<std::string> classes;
};

// Cascaded declarations of the rules matching stack.back() (ancestors
// before it, root first), lowest precedence first.
void matchRules(const StyleSheet& sheet, const std::vector<const ElementInfo*>& stack,
                Declarations& out);

} // namespace Rich
