#include "main.h"

Popup::Popup(const char *title_param, const char *message_param) {
    title = strdup(title_param);
    messages.insert(string(message_param));
}

Popup::~Popup() {
    free(title);
    messages.clear();
}

Popup *popup = NULL;

void add_popup_by_stream(const char *title, std::basic_ostream<char, std::char_traits<char>> &ostream) {
    std::stringstream ss;
    ss << ostream.rdbuf();
    if (popup == NULL) {
        popup = new Popup(title, ss.str().c_str());
    } else {
        popup->messages.insert(ss.str().c_str());
    }
}

// A question (buttons Yes and No): only when no other popup is open, whose messages it would get
bool add_question_popup(const char *title, const char *message, void (*on_answer)(bool yes)) {
    if (popup != NULL) {
        return false;
    }
    popup = new Popup(title, message);
    popup->on_answer = on_answer;
    return true;
}
