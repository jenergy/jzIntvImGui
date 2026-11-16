// Thanks to https://stackoverflow.com/questions/216823/whats-the-best-way-to-trim-stdstring

#include "main.h"

// trim from start (in place)
// unsigned char: a byte of a UTF-8 letter (e.g. "é") is a negative char where char is signed (x86, Windows), and
// std::isspace() of a negative value is undefined (was int ch)
void ltrim(std::string &s) {
    s.erase(s.begin(), std::find_if(s.begin(), s.end(), [](unsigned char ch) {
        return !std::isspace(ch);
    }));
}

// trim from end (in place)
static inline void rtrim(std::string &s) {
    s.erase(std::find_if(s.rbegin(), s.rend(), [](unsigned char ch) {
        return !std::isspace(ch);
    }).base(), s.end());
}

// trim from both ends (in place)
void trim(std::string &s) {
    ltrim(s);
    rtrim(s);
}

// trim from start (copying)
static inline std::string ltrim_copy(std::string s) {
    ltrim(s);
    return s;
}

// trim from end (copying)
static inline std::string rtrim_copy(std::string s) {
    rtrim(s);
    return s;
}

char *replaceWord(const char *s, const char *oldW, const char *newW) {
    char *result;
    int i, cnt = 0;
    int newWlen = strlen(newW);
    int oldWlen = strlen(oldW);
    if (oldWlen == 0) {
        // nothing to replace (the loops below never ended: an empty word is found at every position, without moving)
        return strdup(s);
    }

    // Counting the number of times old word
    // occur in the string
    for (i = 0; s[i] != '\0'; i++) {
        if (strstr(&s[i], oldW) == &s[i]) {
            cnt++;

            // Jumping to index after the old word.
            i += oldWlen - 1;
        }
    }

    // Making new string of enough length
    result = (char *) malloc(i + cnt * (newWlen - oldWlen) + 1);

    i = 0;
    while (*s) {
        // compare the substring with the result
        if (strstr(s, oldW) == s) {
            strcpy(&result[i], newW);
            i += newWlen;
            s += oldWlen;
        } else
            result[i++] = *s++;
    }

    result[i] = '\0';
    return result;
}

char *findWord(const char *s, const char *oldW) {
    int i = 0;
    for (i = 0; s[i] != '\0'; i++) {
        if (strstr(&s[i], oldW) == &s[i]) {
            return const_cast<char *>(&s[i]);
        }
    }
    return NULL;
}

bool startsWith(const char *a, const char *b) {
    if (strncmp(a, b, strlen(b)) == 0) return 1;
    return 0;
}

std::vector<std::string> split(const char *str, const char *delimiter, bool accept_empty) {
    using namespace std;
    vector<string> res;
    size_t pos = 0;
    string token;
    string s = str;
    if (strcmp("", delimiter)) {
        while ((pos = s.find(delimiter)) != std::string::npos) {
            token = s.substr(0, pos);
            trim(token);
            if (!token.empty() || accept_empty) {
                res.push_back(token);
            }
            s.erase(0, pos + strlen(delimiter));
        }
        if (!s.empty() || accept_empty) {
            res.push_back(s);
        }
    } else {
        pos = 1;
        while (!s.empty()) {
            token = s.substr(0, pos);
            if (!token.empty()) {
                if ((strcmp(" ", token.c_str()) || (res.size() > 0 && strcmp(" ", res.at(res.size() - 1).c_str())))) {
                    res.push_back(token);
                }
            }
            s.erase(0, pos);
        }
    }

    return res;
}

// The end of the first row of text that fits in "size" pixels, measured by Dear ImGui with the current font. Before point
// 17 of the todo list: our own wrap, measuring the text word by word (and char by char for a long word).
// - word wrap of Dear ImGui (the one of TextWrapped()): it breaks after the blanks and after .,;!?" (a word longer than a
//   row is cut);
// - cut_anywhere (the URLs): as many characters as fit, as before (a row fits when it is at most "size" pixels wide).
static const char *end_of_row(const char *text, const char *text_end, int size, bool cut_anywhere) {
    ImFont *font = ImGui::GetFont();
    if (!cut_anywhere) {
        return font->CalcWordWrapPosition(ImGui::GetFontSize(), text, text_end, (float) size);
    }
    const char *nl = (const char *) memchr(text, '\n', text_end - text);
    const char *remaining = text;
    font->CalcTextSizeA(ImGui::GetFontSize(), (float) size + 0.01f, 0.0f, text, nl != nullptr ? nl : text_end, &remaining);
    return remaining > text ? remaining : text + ImTextCountUtf8BytesFromChar(text, text_end); // at least one character
}

// The rows of a text (trimmed) in "size" pixels
vector<std::string> get_vector_string(string str, int size, bool cut_anywhere) {
    trim(str);
    vector<std::string> res;
    const char *s = str.c_str();
    const char *end = s + str.size();
    do {
        const char *eol = end_of_row(s, end, size, cut_anywhere);
        string row(s, eol);
        trim(row);
        res.push_back(row);
        s = ImTextCalcWordWrapNextLineStart(eol, end); // skips the blanks (and a '\n') after the row
    } while (s < end);
    return res;
}

// The name of a game on two rows at most (list of the games): the first row that fits in "size" pixels, then "\n" and all
// the rest (it can be longer than a row)
char *wrap_string_by_size(char *str, int size) {
    string text(str);
    trim(text);
    const char *s = text.c_str();
    const char *end = s + text.size();
    const char *eol = end_of_row(s, end, size, false);
    if (eol >= end) {
        return strdup(s);
    }
    string first(s, eol);
    string rest(ImTextCalcWordWrapNextLineStart(eol, end), end);
    trim(first);
    trim(rest);
    return strdup(first.append("\n").append(rest).c_str());
}

int strlen_trim(char *str) {
    if (str == NULL) {
        return 0;
    }
    std::string s(str);
    trim(s);
    int res = strlen(s.c_str());
    return res;
}

float string_to_float(char *val) {
    char *p = NULL;
    char *q = val;

    if (val == NULL) {
        THROW_BY_STREAM("Error converting to float (string_to_float): empty value");
    }

    errno = 0;
    float res = strtof(q, &p);
    if (errno != 0 || *p != '\0') {
        THROW_BY_STREAM("Error converting to float (string_to_float): '" << val << "'");
    }

    int len = strlen_trim(val);
    if (len == 0) {
        THROW_BY_STREAM("Error converting to float (string_to_float): empty value");
    }

    if (res < 0) {
        THROW_BY_STREAM("Error converting to float (string_to_float): negative value");
    }
    return res;
}

uint32_t string_to_int(char *val) {
    char *p = NULL;
    char *q = val;

    if (val == NULL) {
        THROW_BY_STREAM("Error converting to int (string_to_int): empty value");
    }

    if (*q == '-') {
        THROW_BY_STREAM("Error converting to int (string_to_int): negative value");
    }
    // 64 bits and a check of the range: before, a number over 32 bits was cut (4294967297 was read as 1)
    unsigned long long res = strtoull(q, &p, 10);
    if (*p != 0 || res > UINT32_MAX) {
        THROW_BY_STREAM("Error converting to int (string_to_int): '" << val << "'");
    }
    int len = strlen_trim(val);
    if (len == 0) {
        THROW_BY_STREAM("Error converting to int (string_to_int): empty value");
    }
    return res;
}

bool string_to_bool(char *val) {
    char *p = NULL;
    char *q = val;

    if (val == NULL) {
        THROW_BY_STREAM("Error converting to bool (string_to_bool): empty value");
    }
    unsigned long long res = strtoull(q, &p, 10); // 64 bits: before, 4294967297 was cut to 1 (true)
    if (*p != 0) {
        THROW_BY_STREAM("Error converting to bool (string_to_bool): '" << val << "'");
    }
    int len = strlen_trim(val);
    if (len == 0) {
        THROW_BY_STREAM("Error converting to bool (string_to_bool): empty value");
    }

    if (res != 0 && res != 1) {
        THROW_BY_STREAM("Error converting to bool (string_to_bool): only 1 and 0 are accepted");
    }
    return res == 1;
}

uint32_t hex_to_uint32(char *val) {
    int len = strlen_trim(val);
    if (len == 0) {
        THROW_BY_STREAM("Error converting to int (hex_to_uint32): empty value");
    }

    if (strncasecmp(val, "0x", 2)) {
        THROW_BY_STREAM("Error converting to uint_32: '" << val << "'");
    }

    char *p = NULL;
    char *q = val + 2;
    // 64 bits and a check of the range: before, a number over 32 bits ("0x" and 300 digits in a damaged ini) was
    // accepted and read with a stringstream that failed
    unsigned long long res = strtoull(q, &p, 16);
    if (p == q || *p != 0 || res > UINT32_MAX) {
        THROW_BY_STREAM("Error converting to int (hex_to_uint32): '" << val << "'");
    }
    return (uint32_t) res;
}

