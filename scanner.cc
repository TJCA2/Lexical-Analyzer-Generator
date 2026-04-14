#include "scanner.h"

Scanner::Scanner(const DFA& dfa, InputBuffer& input)
    : dfa_(dfa), input_(input) {}

// ── public ────────────────────────────────────────────────────────────────────

Token Scanner::GetToken() {
    if (!lookahead_.empty()) {
        Token t = lookahead_.front();
        lookahead_.pop_front();
        return t;
    }
    return ReadNextToken();
}

Token Scanner::Peek(int k) {
    while ((int)lookahead_.size() < k)
        lookahead_.push_back(ReadNextToken());
    return lookahead_[k - 1];
}

// ── private ───────────────────────────────────────────────────────────────────

Token Scanner::ReadNextToken() {
    // Drain EOF once input is exhausted.
    if (input_.EndOfInput())
        return {"END_OF_FILE", "", input_.GetLineNumber()};

    int token_start_line = input_.GetLineNumber();
    int cur_state        = dfa_.start;

    std::string consumed;       // characters read so far this scan
    std::string last_lexeme;    // lexeme at the last accepting state
    std::string last_token_type;
    size_t      last_accept_pos  = 0; // index into consumed at last accept

    // Check if start state itself is accepting (handles zero-length matches for
    // patterns like a? at position where a is absent — uncommon but correct).
    if (dfa_.states[cur_state].is_accepting) {
        last_lexeme     = "";
        last_token_type = dfa_.states[cur_state].token_type;
        last_accept_pos = 0;
    }

    while (true) {
        int c = input_.GetChar();
        if (c == InputBuffer::END) break;

        // Out-of-range characters cannot appear in any DFA transition.
        if (c < 0 || c >= 128) {
            // Treat as unrecognised; push back and stop.
            input_.UngetChar(c);
            break;
        }

        int next_state = dfa_.states[cur_state].transitions[c];
        if (next_state == -1) {
            // Dead — push back this character and stop.
            input_.UngetChar(c);
            break;
        }

        consumed += (char)c;
        cur_state = next_state;

        if (dfa_.states[cur_state].is_accepting) {
            last_lexeme      = consumed;
            last_token_type  = dfa_.states[cur_state].token_type;
            last_accept_pos  = consumed.size();
        }
    }

    if (!last_token_type.empty()) {
        // Push back any characters consumed beyond the last accept position.
        for (size_t i = consumed.size(); i > last_accept_pos; --i)
            input_.UngetChar((unsigned char)consumed[i - 1]);
        return {last_token_type, last_lexeme, token_start_line};
    }

    // No accepting state was ever reached.
    if (consumed.empty()) {
        // We read one character and had no transition — emit ERROR for it.
        int c = input_.GetChar();
        if (c == InputBuffer::END)
            return {"END_OF_FILE", "", input_.GetLineNumber()};
        return {"ERROR", std::string(1, (char)c), token_start_line};
    }

    // Consumed chars but never accepted — emit ERROR for the first character
    // and push the rest back (maximal-munch error recovery).
    for (size_t i = consumed.size(); i > 1; --i)
        input_.UngetChar((unsigned char)consumed[i - 1]);
    return {"ERROR", std::string(1, consumed[0]), token_start_line};
}
