#include "parser.h"
#include <iostream>
#include <cstdlib>
#include <set>

SpecParser::SpecParser(SpecLexer& lexer) : lexer_(lexer) {}

std::vector<TokenRule> SpecParser::Parse() {
    // Expect opening %%
    Expect(SpecTokenType::PERCENT_PERCENT, "start of spec");

    std::vector<TokenRule> rules;
    std::set<std::string>  seen_names;
    int priority = 0;

    while (true) {
        SpecToken t = lexer_.Peek();

        if (t.type == SpecTokenType::PERCENT_PERCENT) {
            lexer_.GetToken(); // consume closing %%
            break;
        }
        if (t.type == SpecTokenType::END_OF_FILE)
            SyntaxError("unexpected end of file; expected '%%' to close spec", t.line);
        if (t.type != SpecTokenType::IDENTIFIER)
            SyntaxError("expected token name (identifier), got '" + t.value + "'", t.line);

        SpecToken name_tok = lexer_.GetToken(); // consume IDENTIFIER
        SpecToken regex_tok = Expect(SpecTokenType::REGEX, "regex after token name '" + name_tok.value + "'");

        if (regex_tok.value.empty())
            SyntaxError("empty regex for token '" + name_tok.value + "'", regex_tok.line);

        if (seen_names.count(name_tok.value))
            SyntaxError("duplicate token name '" + name_tok.value + "'", name_tok.line);

        seen_names.insert(name_tok.value);
        rules.push_back({name_tok.value, regex_tok.value, priority++});
    }

    if (rules.empty())
        SyntaxError("spec contains no token rules", 0);

    // Consume optional trailing content after closing %%
    return rules;
}

SpecToken SpecParser::Expect(SpecTokenType type, const std::string& context) {
    SpecToken t = lexer_.GetToken();
    if (t.type != type)
        SyntaxError("expected " + context + ", got '" + t.value + "'", t.line);
    return t;
}

void SpecParser::SyntaxError(const std::string& msg, int line) {
    if (line > 0)
        std::cerr << "spec error (line " << line << "): " << msg << "\n";
    else
        std::cerr << "spec error: " << msg << "\n";
    std::exit(1);
}
