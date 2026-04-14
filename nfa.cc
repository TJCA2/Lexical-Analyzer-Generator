#include "nfa.h"
#include <iostream>
#include <cstdlib>
#include <stdexcept>
#include <algorithm>

// ── helpers ───────────────────────────────────────────────────────────────────

int NFABuilder::NewState() {
    int id = (int)states_.size();
    states_.push_back(NFAState{id, {}, {}, false, "", -1});
    return id;
}

void NFABuilder::RegexError(const std::string& msg,
                            const std::string& regex, size_t pos) {
    std::cerr << "regex error at position " << pos
              << " in '" << regex << "': " << msg << "\n";
    std::exit(1);
}

// ── Thompson primitives ───────────────────────────────────────────────────────

NFA NFABuilder::BuildChar(int c) {
    int s = NewState(), a = NewState();
    states_[s].transitions[c].push_back(a);
    return {s, a};
}

NFA NFABuilder::BuildEpsilon() {
    int s = NewState(), a = NewState();
    states_[s].epsilon.push_back(a);
    return {s, a};
}

NFA NFABuilder::BuildConcat(NFA n1, NFA n2) {
    states_[n1.accept].epsilon.push_back(n2.start);
    return {n1.start, n2.accept};
}

NFA NFABuilder::BuildUnion(NFA n1, NFA n2) {
    int s = NewState(), a = NewState();
    states_[s].epsilon.push_back(n1.start);
    states_[s].epsilon.push_back(n2.start);
    states_[n1.accept].epsilon.push_back(a);
    states_[n2.accept].epsilon.push_back(a);
    return {s, a};
}

NFA NFABuilder::BuildStar(NFA n) {
    int s = NewState(), a = NewState();
    states_[s].epsilon.push_back(n.start);
    states_[s].epsilon.push_back(a);
    states_[n.accept].epsilon.push_back(n.start);
    states_[n.accept].epsilon.push_back(a);
    return {s, a};
}

NFA NFABuilder::BuildPlus(NFA n) {
    // a+ = a a*
    return BuildConcat(n, BuildStar(n));
}

NFA NFABuilder::BuildOptional(NFA n) {
    // a? = a | ε
    int s = NewState(), a = NewState();
    states_[s].epsilon.push_back(n.start);
    states_[s].epsilon.push_back(a);
    states_[n.accept].epsilon.push_back(a);
    return {s, a};
}

NFA NFABuilder::BuildCharSet(const std::vector<int>& chars) {
    if (chars.empty()) {
        std::cerr << "regex error: empty character class\n";
        std::exit(1);
    }
    int s = NewState(), a = NewState();
    for (int c : chars)
        states_[s].transitions[c].push_back(a);
    return {s, a};
}

// ── public entry points ───────────────────────────────────────────────────────

NFA NFABuilder::BuildFromRegex(const std::string& regex,
                               const std::string& token_type,
                               int                priority) {
    if (regex.empty()) {
        std::cerr << "regex error: empty pattern for token '" << token_type << "'\n";
        std::exit(1);
    }
    size_t pos = 0;
    NFA n = ParseRegex(regex, pos);
    if (pos != regex.size())
        RegexError("unexpected character", regex, pos);
    states_[n.accept].is_accepting = true;
    states_[n.accept].token_type   = token_type;
    states_[n.accept].priority     = priority;
    return n;
}

NFA NFABuilder::BuildMaster(const std::vector<TokenRule>& rules) {
    int master_start = NewState();
    int master_accept = NewState(); // unused accept; real accepts are per-token

    for (const auto& rule : rules) {
        NFA n = BuildFromRegex(rule.regex, rule.name, rule.priority);
        states_[master_start].epsilon.push_back(n.start);
    }
    // master_accept not wired — each token's own accept state is the real accept.
    // We return the structure for the caller's reference; accept field is unused.
    return {master_start, master_accept};
}

// ── regex parser ──────────────────────────────────────────────────────────────
// Grammar (lowest to highest precedence):
//   regex  → concat ('|' concat)*
//   concat → repeat+
//   repeat → atom ('*' | '+' | '?')?
//   atom   → CHAR | '.' | '[' class ']' | '(' regex ')' | '\' CHAR

NFA NFABuilder::ParseRegex(const std::string& s, size_t& pos) {
    NFA n = ParseConcat(s, pos);
    while (pos < s.size() && s[pos] == '|') {
        ++pos;
        if (pos >= s.size())
            RegexError("expected expression after '|'", s, pos);
        NFA right = ParseConcat(s, pos);
        n = BuildUnion(n, right);
    }
    return n;
}

NFA NFABuilder::ParseConcat(const std::string& s, size_t& pos) {
    // Parse one or more repeat-level expressions and concatenate them.
    auto is_atom_start = [](char c) {
        return c != '|' && c != ')' && c != '*' && c != '+' && c != '?';
    };

    if (pos >= s.size() || !is_atom_start(s[pos]))
        RegexError("expected expression", s, pos);

    NFA n = ParseRepeat(s, pos);
    while (pos < s.size() && is_atom_start(s[pos]))
        n = BuildConcat(n, ParseRepeat(s, pos));
    return n;
}

NFA NFABuilder::ParseRepeat(const std::string& s, size_t& pos) {
    NFA n = ParseAtom(s, pos);
    if (pos < s.size()) {
        if (s[pos] == '*') { ++pos; return BuildStar(n); }
        if (s[pos] == '+') { ++pos; return BuildPlus(n); }
        if (s[pos] == '?') { ++pos; return BuildOptional(n); }
    }
    return n;
}

int NFABuilder::ParseEscape(const std::string& s, size_t& pos) {
    // pos points to the char after '\'
    if (pos >= s.size())
        RegexError("trailing backslash", s, pos);
    char c = s[pos++];
    switch (c) {
        case 'n':  return '\n';
        case 't':  return '\t';
        case 'r':  return '\r';
        case '\\': return '\\';
        case '.':  return '.';
        case '(':  return '(';
        case ')':  return ')';
        case '[':  return '[';
        case ']':  return ']';
        case '{':  return '{';
        case '}':  return '}';
        case '*':  return '*';
        case '+':  return '+';
        case '?':  return '?';
        case '|':  return '|';
        case '^':  return '^';
        case '-':  return '-';
        case '"':  return '"';
        case '\'': return '\'';
        case '0':  return '\0';
        default:
            // For any other character, treat \x as the literal character x.
            return (unsigned char)c;
    }
}

NFA NFABuilder::ParseAtom(const std::string& s, size_t& pos) {
    if (pos >= s.size())
        RegexError("expected atom", s, pos);

    char c = s[pos];

    // Grouping
    if (c == '(') {
        ++pos;
        NFA n = ParseRegex(s, pos);
        if (pos >= s.size() || s[pos] != ')')
            RegexError("unmatched '('", s, pos);
        ++pos;
        return n;
    }

    // Character class [...]
    if (c == '[') {
        ++pos;
        return ParseCharClass(s, pos);
    }

    // Escape sequence
    if (c == '\\') {
        ++pos;
        return BuildChar(ParseEscape(s, pos));
    }

    // Wildcard: any char except newline
    if (c == '.') {
        ++pos;
        std::vector<int> chars;
        for (int i = 0; i < 128; ++i)
            if (i != '\n') chars.push_back(i);
        return BuildCharSet(chars);
    }

    // Literal character
    ++pos;
    if ((unsigned char)c >= 128) {
        std::cerr << "warning: non-ASCII character in regex, treating as literal\n";
    }
    return BuildChar((unsigned char)c);
}

NFA NFABuilder::ParseCharClass(const std::string& s, size_t& pos) {
    // pos is just after '['
    bool negate = false;
    if (pos < s.size() && s[pos] == '^') {
        negate = true;
        ++pos;
    }

    std::vector<bool> in_class(128, false);
    bool first = true;

    while (pos < s.size() && (s[pos] != ']' || first)) {
        first = false;
        int lo, hi;

        if (s[pos] == '\\') {
            ++pos;
            lo = ParseEscape(s, pos);
        } else {
            lo = (unsigned char)s[pos++];
        }

        // Range: lo-hi
        if (pos + 1 < s.size() && s[pos] == '-' && s[pos + 1] != ']') {
            ++pos; // consume '-'
            if (s[pos] == '\\') {
                ++pos;
                hi = ParseEscape(s, pos);
            } else {
                hi = (unsigned char)s[pos++];
            }
            if (lo > hi)
                RegexError("invalid character class range", s, pos);
            for (int i = lo; i <= hi && i < 128; ++i)
                in_class[i] = true;
        } else {
            if (lo < 128) in_class[lo] = true;
        }
    }

    if (pos >= s.size() || s[pos] != ']')
        RegexError("unmatched '['", s, pos);
    ++pos; // consume ']'

    std::vector<int> chars;
    for (int i = 0; i < 128; ++i) {
        bool include = negate ? !in_class[i] : in_class[i];
        if (include) chars.push_back(i);
    }

    if (chars.empty())
        RegexError("empty character class", s, pos);

    return BuildCharSet(chars);
}
