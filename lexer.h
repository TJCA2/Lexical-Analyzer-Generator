#pragma once
#include "inputbuf.h"
#include <string>
#include <deque>

enum class SpecTokenType {
    PERCENT_PERCENT,  // %%
    IDENTIFIER,       // [a-zA-Z_][a-zA-Z0-9_]*
    REGEX,            // rest of line after identifier+whitespace
    END_OF_FILE,
    ERROR
};

struct SpecToken {
    SpecTokenType type;
    std::string   value;
    int           line;
};

class SpecLexer {
public:
    explicit SpecLexer(InputBuffer& buf);

    SpecToken GetToken();
    SpecToken Peek(int k = 1);  // 1-indexed; does not consume

private:
    InputBuffer&        buf_;
    std::deque<SpecToken> lookahead_;
    bool                after_name_ = false;  // next call should return REGEX

    SpecToken ReadNext();
    void      SkipLineWhitespace();    // skip spaces and tabs only
    void      SkipWhitespaceAndLines();// skip spaces, tabs, and newlines
};
