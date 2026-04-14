#pragma once
#include <fstream>
#include <string>
#include <vector>

class InputBuffer {
public:
    static const int END = -1;

    explicit InputBuffer(const std::string& filename);
    ~InputBuffer();

    int  GetChar();
    void UngetChar(int c);
    bool EndOfInput();
    int  GetLineNumber() const { return line_; }

private:
    std::ifstream    file_;
    std::vector<int> unget_stack_;
    int              line_ = 1;
};
