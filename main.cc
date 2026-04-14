#include "inputbuf.h"
#include "lexer.h"
#include "parser.h"
#include "nfa.h"
#include "dfa.h"
#include "scanner.h"

#include <iostream>
#include <cstdlib>
#include <string>

static void Usage(const char* prog) {
    std::cerr << "Usage: " << prog << " <spec.lex> <input.txt>\n";
    std::exit(1);
}

int main(int argc, char* argv[]) {
    if (argc != 3) Usage(argv[0]);

    const std::string spec_path  = argv[1];
    const std::string input_path = argv[2];

    // ── Phase 4 & 5: Parse the spec file ─────────────────────────────────────
    InputBuffer spec_buf = [&]() -> InputBuffer {
        try { return InputBuffer(spec_path); }
        catch (const std::exception& e) {
            std::cerr << "error: " << e.what() << "\n";
            std::exit(1);
        }
    }();
    SpecLexer   spec_lexer(spec_buf);
    SpecParser  spec_parser(spec_lexer);

    std::vector<TokenRule> rules = spec_parser.Parse();

    // ── Phase 6: Build per-token NFAs and combine into master NFA ────────────
    NFABuilder nfa_builder;
    NFA master = nfa_builder.BuildMaster(rules);

    // ── Phase 7: Subset construction → DFA ───────────────────────────────────
    DFABuilder dfa_builder;
    DFA dfa = dfa_builder.Build(nfa_builder, master);

    // ── Phase 8: Hopcroft's minimization ─────────────────────────────────────
    dfa = dfa_builder.Minimize(dfa);

    // ── Phase 9: Simulate the DFA on the input file ───────────────────────────
    InputBuffer input_buf = [&]() -> InputBuffer {
        try { return InputBuffer(input_path); }
        catch (const std::exception& e) {
            std::cerr << "error: " << e.what() << "\n";
            std::exit(1);
        }
    }();
    Scanner     scanner(dfa, input_buf);

    while (true) {
        Token t = scanner.GetToken();
        if (t.type == "END_OF_FILE") break;
        std::cout << t.line << ":" << t.type << " \"" << t.lexeme << "\"\n";
    }

    return 0;
}
