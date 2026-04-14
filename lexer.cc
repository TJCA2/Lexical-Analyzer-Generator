#include "lexer.h"
#include <cctype>

SpecLexer::SpecLexer(InputBuffer& buf) : buf_(buf) {}

// ── public ────────────────────────────────────────────────────────────────────

SpecToken SpecLexer::GetToken() {
    if (!lookahead_.empty()) {
        SpecToken t = lookahead_.front();
        lookahead_.pop_front();
        return t;
    }
    return ReadNext();
}

SpecToken SpecLexer::Peek(int k) {
    while ((int)lookahead_.size() < k)
        lookahead_.push_back(ReadNext());
    return lookahead_[k - 1];
}

// ── private ───────────────────────────────────────────────────────────────────

void SpecLexer::SkipLineWhitespace() {
    int c;
    while ((c = buf_.GetChar()) != InputBuffer::END && (c == ' ' || c == '\t'))
        ;
    if (c != InputBuffer::END) buf_.UngetChar(c);
}

void SpecLexer::SkipWhitespaceAndLines() {
    int c;
    while ((c = buf_.GetChar()) != InputBuffer::END &&
           (c == ' ' || c == '\t' || c == '\n' || c == '\r'))
        ;
    if (c != InputBuffer::END) buf_.UngetChar(c);
}

SpecToken SpecLexer::ReadNext() {
    // After reading an identifier, the next token is the regex (rest of line).
    if (after_name_) {
        after_name_ = false;
        SkipLineWhitespace();
        int line = buf_.GetLineNumber();
        std::string regex;
        int c;
        while ((c = buf_.GetChar()) != InputBuffer::END && c != '\n' && c != '\r')
            regex += (char)c;
        if (c == '\r') {
            int next = buf_.GetChar();
            if (next != '\n') buf_.UngetChar(next);
        }
        if (regex.empty()) {
            // Trim trailing whitespace.
        }
        return {SpecTokenType::REGEX, regex, line};
    }

    SkipWhitespaceAndLines();

    int line = buf_.GetLineNumber();
    int c = buf_.GetChar();

    if (c == InputBuffer::END)
        return {SpecTokenType::END_OF_FILE, "", line};

    // Check for %%
    if (c == '%') {
        int next = buf_.GetChar();
        if (next == '%')
            return {SpecTokenType::PERCENT_PERCENT, "%%", line};
        buf_.UngetChar(next);
        return {SpecTokenType::ERROR, "%", line};
    }

    // Identifier: [a-zA-Z_][a-zA-Z0-9_]*
    if (std::isalpha(c) || c == '_') {
        std::string name;
        name += (char)c;
        while ((c = buf_.GetChar()) != InputBuffer::END &&
               (std::isalnum(c) || c == '_'))
            name += (char)c;
        if (c != InputBuffer::END) buf_.UngetChar(c);
        after_name_ = true;
        return {SpecTokenType::IDENTIFIER, name, line};
    }

    return {SpecTokenType::ERROR, std::string(1, (char)c), line};
}
