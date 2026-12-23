#include "Script.h"

#include <glib.h>

#include <algorithm>
#include <charconv>
#include <cmath>
#include <cstring>

namespace script {
namespace {

// Raw mode: old scripts are not always UTF-8, and \w and \d stay ASCII.
GRegex* compile(const char* pattern)
{
    return g_regex_new(pattern, GRegexCompileFlags(G_REGEX_RAW | G_REGEX_OPTIMIZE | G_REGEX_NEWLINE_ANYCRLF),
                       GRegexMatchFlags(0), nullptr);
}

struct Match {
    GMatchInfo* info = nullptr;
    const char* text;
    bool found;
    Match(const GRegex* regex, const char* s, size_t length)
        : text(s), found(g_regex_match_full(regex, s, gssize(length), 0, GRegexMatchFlags(0), &info, nullptr)) {}
    Match(const Match&) = delete;
    ~Match() { g_match_info_free(info); }
    bool span(int group, int& from, int& to) const { return g_match_info_fetch_pos(info, group, &from, &to) && from >= 0; }
    std::string get(int group) const
    {
        int from, to;
        return span(group, from, to) ? std::string(text + from, size_t(to - from)) : std::string();
    }
};

double number(const std::string& s) { return g_ascii_strtod(s.c_str(), nullptr); }

std::string trim(const std::string& s)
{
    size_t from = 0, to = s.size();
    while (from < to && g_ascii_isspace(s[from])) from++;
    while (to > from && g_ascii_isspace(s[to - 1])) to--;
    return s.substr(from, to - from);
}

// What is shown goes to widgets, which only take UTF-8.
std::string label(const std::string& s)
{
    const std::string t = trim(s);
    if (g_utf8_validate(t.data(), gssize(t.size()), nullptr)) return t;
    char* valid = g_utf8_make_valid(t.data(), gssize(t.size()));
    std::string out = valid;
    g_free(valid);
    return out;
}

// Where the number assigned to the variable is, in the first assignment of the code.
bool variable(const std::string& code, const std::string& key, int& from, int& to)
{
    const std::string pattern = "(?<![\\w.])" + key + "\\s*=\\s*(-?\\d+\\.?\\d*)\\s*;";
    GRegex* regex = compile(pattern.c_str());
    bool found = false;
    {
        Match m(regex, code.data(), code.size());
        found = m.found && m.span(1, from, to);
    }
    g_regex_unref(regex);
    return found;
}

int decimals(double step)
{
    if (step == std::floor(step)) return 0;
    char buffer[400];
    const auto end = std::to_chars(buffer, buffer + sizeof buffer, step, std::chars_format::fixed).ptr;
    const char* dot = std::find(buffer, end, '.');
    const int count = dot == end ? 0 : int(end - dot - 1);
    return std::min(6, std::max(2, count));
}

} // namespace

Info parse(const std::string& code)
{
    static GRegex* const list = compile(R"((\w+):(-?\d+\.?\d*)?<(-?\d+\.?\d*),(-?\d+\.?\d*),?(-?\d+\.?\d*)?\{([^}]*)\}>(.+))");
    static GRegex* const range = compile(R"((\w+):(-?\d+\.?\d*)?<(-?\d+\.?\d*),(-?\d+\.?\d*),?(-?\d+\.?\d*)?>(.+))");
    static GRegex* const description = compile(R"((?:^|\n)desc:([^\n]*))");
    static GRegex* const tags = compile(R"((?:^|\n)[\W/]*tags:([^\n]*))");

    Info info;
    for (size_t at = 0; at < code.size();) {
        size_t next = code.find('\n', at);
        if (next == std::string::npos) next = code.size();
        const char* line = code.data() + at;
        size_t length = next - at;
        at = next + 1;
        if (length && line[length - 1] == '\r') length--;
        if (!std::memchr(line, '<', length)) continue; // cheap: most lines are code

        Match asList(list, line, length);
        Match asRange(range, line, asList.found ? 0 : length);
        const bool isList = asList.found;
        const Match& m = isList ? asList : asRange;
        if (!m.found) continue;

        Param p;
        p.key = m.get(1);
        p.min = number(m.get(3));
        p.max = number(m.get(4));
        int from, to, unused;
        if (!(p.min < p.max) || !variable(code, p.key, from, to)) continue;
        const std::string assigned = code.substr(size_t(from), size_t(to - from));
        if (m.span(2, unused, unused)) {
            p.hasDefault = true;
            p.def = number(m.get(2));
        }
        if (isList) {
            p.step = 1;
            const std::string all = m.get(6);
            for (size_t a = 0;;) {
                const size_t comma = all.find(',', a);
                p.options.push_back(label(all.substr(a, comma == std::string::npos ? comma : comma - a)));
                if (comma == std::string::npos) break;
                a = comma + 1;
            }
            p.text = label(m.get(7));
        } else {
            const double step = number(m.get(5));
            p.step = step != 0 ? step : 0.1;
            p.text = label(m.get(6));
        }
        p.value = std::min(p.max, std::max(p.min, number(assigned)));
        p.digits = decimals(p.step);
        info.params.push_back(std::move(p));
    }

    Match desc(description, code.data(), code.size());
    if (desc.found) info.description = label(desc.get(1));

    Match tag(tags, code.data(), code.size());
    if (tag.found) {
        const std::string all = label(tag.get(1));
        for (size_t a = 0; a < all.size();) {
            size_t b = a;
            while (b < all.size() && !g_ascii_isspace(all[b])) b++;
            if (b > a) info.tags.push_back(all.substr(a, b - a));
            a = b + 1;
        }
    }
    return info;
}

std::string setValue(const std::string& code, const Param& param, double value)
{
    int from, to;
    if (!variable(code, param.key, from, to)) return code;

    if (value == 0) value = 0; // no "-0"
    char format[16], text[400];
    // A tie is written away from zero, as the other apps do; printf would take the even digit.
    g_snprintf(format, sizeof format, "%%.%df", param.digits + 40);
    g_ascii_formatd(text, sizeof text, format, value);
    if (const char* dot = std::strchr(text, '.')) {
        const char* rest = dot + 1 + param.digits;
        if (*rest == '5' && std::strspn(rest + 1, "0") == std::strlen(rest + 1))
            value = std::nextafter(value, value < 0 ? -HUGE_VAL : HUGE_VAL);
    }
    g_snprintf(format, sizeof format, "%%.%df", param.digits);
    g_ascii_formatd(text, sizeof text, format, value);

    std::string out = code;
    out.replace(size_t(from), size_t(to - from), text);
    return out;
}

} // namespace script
