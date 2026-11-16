#include <string>
#include <set>

#define ADD_POPUP(x,y) {std::stringstream popup_variable; add_popup_by_stream(x, popup_variable << y);}

using namespace std;
class Popup {
public:
    Popup(const char* title, const char* message);

    ~Popup();
    char* title;
    set<string> messages;
    // A question has the buttons Yes and No instead of OK: on_answer(true) for Yes. yes_selected = the button chosen
    // with the arrows / D-pad, answered with Enter / A
    void (*on_answer)(bool yes) = nullptr;
    bool yes_selected = true;
    bool answered = false; // the popup may stay open one more frame: on_answer is called only once
};
