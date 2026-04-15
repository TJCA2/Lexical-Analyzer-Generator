#include "inputbuf.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

InputBuffer::InputBuffer(const std::string& filename) {
    auto f = std::make_unique<std::ifstream>(filename);
    if (!f->is_open())
        throw std::runtime_error("Cannot open file: " + filename);
    stream_ = std::move(f);
}

InputBuffer InputBuffer::FromString(const std::string& content) {
    InputBuffer buf;
    buf.stream_ = std::make_unique<std::istringstream>(content);
    return buf;
}

int InputBuffer::GetChar() {
    if (!unget_stack_.empty()) {
        int c = unget_stack_.back();
        unget_stack_.pop_back();
        if (c == '\n') line_++;
        return c;
    }
    int c = stream_->get();
    if (c == std::istream::traits_type::eof())
        return END;
    if (c == '\n') line_++;
    return c;
}

void InputBuffer::UngetChar(int c) {
    if (c == END) return;
    if (c == '\n') line_--;
    unget_stack_.push_back(c);
}

bool InputBuffer::EndOfInput() {
    if (!unget_stack_.empty()) return false;
    int c = stream_->peek();
    return c == std::istream::traits_type::eof();
}
