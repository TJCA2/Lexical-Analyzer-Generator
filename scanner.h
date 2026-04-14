#pragma once
#include "dfa.h"
#include "inputbuf.h"
#include <string>
#include <deque>

struct Token {
    std::string type;    // e.g. "NUMBER", "ERROR", "END_OF_FILE"
    std::string lexeme;  // the matched text
    int         line;    // 1-indexed line number where token begins
};

class Scanner {
public:
    Scanner(const DFA& dfa, InputBuffer& input);

    Token GetToken();
    Token Peek(int k = 1);  // 1-indexed lookahead; does not consume

private:
    const DFA&          dfa_;
    InputBuffer&        input_;
    std::deque<Token>   lookahead_;

    Token ReadNextToken();
};
