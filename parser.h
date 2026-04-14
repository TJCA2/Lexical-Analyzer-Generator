#pragma once
#include "lexer.h"
#include <string>
#include <vector>

struct TokenRule {
    std::string name;    // token type name, e.g. "NUMBER"
    std::string regex;   // regex pattern, e.g. "[0-9]+"
    int         priority;// 0-indexed declaration order; lower = higher priority
};

class SpecParser {
public:
    explicit SpecParser(SpecLexer& lexer);

    // Returns the ordered list of token rules defined between the %% delimiters.
    // Prints an error to stderr and exits on any syntax or semantic error.
    std::vector<TokenRule> Parse();

private:
    SpecLexer& lexer_;

    SpecToken Expect(SpecTokenType type, const std::string& context);
    [[noreturn]] void SyntaxError(const std::string& msg, int line);
};
