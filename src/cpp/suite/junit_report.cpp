/**
 * @file junit_report.cpp
 * @brief Implementation of the pure JUnit XML report reader (#130): a small, strict XML reader (elements,
 *        attributes, text, CDATA, comments, processing instructions, predefined and numeric entities) and the
 *        mapping of `<testcase>` elements to outcomes. No IO, no DTD processing, no external entities.
 */
#include "junit_report.hpp"

#include <algorithm>
#include <utility>

namespace prk {

namespace {

/** @brief Deepest element nesting accepted; deeper documents are rejected instead of exhausting the stack. */
constexpr std::size_t kMaximumNestingDepth = 256;

/** @brief One parsed XML element. */
struct XmlElement {
    std::string name;                                             ///< Tag name, prefix included.
    std::vector<std::pair<std::string, std::string>> attributes;  ///< Decoded attribute values, in order.
    std::vector<XmlElement> children;                             ///< Child elements, in order.
    std::string text;                                             ///< Character data and CDATA directly inside.
    std::size_t line = 0;                                         ///< 1-based line of the start tag.

    /** @brief Returns the value of attribute @p attribute_name, or "" when absent. */
    [[nodiscard]] std::string_view find_attribute(std::string_view attribute_name) const {
        for (const auto& [attribute, value] : attributes) {
            if (attribute == attribute_name) {
                return value;
            }
        }
        return {};
    }
};

/**
 * @brief Returns @p text with every line end ("\r\n" or a lone "\r") turned into "\n", as XML 1.0 section 2.11
 *        requires of a parser, so reports checked out with CRLF line ends read the same as LF ones.
 *        Character references such as &#13; are decoded later and so stay as written.
 */
std::string normalize_xml_line_ends(std::string_view text) {
    std::string normalized;
    normalized.reserve(text.size());
    for (std::size_t index = 0; index < text.size(); ++index) {
        if (text[index] != '\r') {
            normalized += text[index];
        } else {
            normalized += '\n';
            if (index + 1 < text.size() && text[index + 1] == '\n')
                ++index;
        }
    }
    return normalized;
}

/** @brief Tells whether @p character is XML white space. */
bool is_xml_space(char character) {
    return character == ' ' || character == '\t' || character == '\n' || character == '\r';
}

/** @brief Tells whether @p character can be part of a tag or attribute name. */
bool is_xml_name_character(char character) {
    return !is_xml_space(character) && character != '/' && character != '>' && character != '<' && character != '=' &&
           character != '"' && character != '\'' && character != '&' && character != '\0';
}

/** @brief Appends @p code_point to @p out_text as UTF-8. */
void append_utf8(std::uint32_t code_point, std::string& out_text) {
    if (code_point < 0x80) {
        out_text += static_cast<char>(code_point);
    } else if (code_point < 0x800) {
        out_text += static_cast<char>(0xC0 | (code_point >> 6));
        out_text += static_cast<char>(0x80 | (code_point & 0x3F));
    } else if (code_point < 0x10000) {
        out_text += static_cast<char>(0xE0 | (code_point >> 12));
        out_text += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        out_text += static_cast<char>(0x80 | (code_point & 0x3F));
    } else {
        out_text += static_cast<char>(0xF0 | (code_point >> 18));
        out_text += static_cast<char>(0x80 | ((code_point >> 12) & 0x3F));
        out_text += static_cast<char>(0x80 | ((code_point >> 6) & 0x3F));
        out_text += static_cast<char>(0x80 | (code_point & 0x3F));
    }
}

/** @brief Reads a numeric character reference body ("#65" or "#x41"); returns nullopt when invalid. */
std::optional<std::uint32_t> read_character_reference(std::string_view body) {
    const bool is_hexadecimal = body.size() > 2 && (body[1] == 'x' || body[1] == 'X');
    const std::string_view digits = body.substr(is_hexadecimal ? 2 : 1);
    if (digits.empty() || digits.size() > 8) {
        return std::nullopt;
    }
    std::uint32_t code_point = 0;
    for (const char digit : digits) {
        const char lower = static_cast<char>(digit | 0x20);
        std::uint32_t value = 0;
        if (digit >= '0' && digit <= '9') {
            value = static_cast<std::uint32_t>(digit - '0');
        } else if (is_hexadecimal && lower >= 'a' && lower <= 'f') {
            value = static_cast<std::uint32_t>(lower - 'a' + 10);
        } else {
            return std::nullopt;
        }
        code_point = code_point * (is_hexadecimal ? 16U : 10U) + value;
    }
    const bool is_surrogate = code_point >= 0xD800 && code_point <= 0xDFFF;
    if (code_point == 0 || code_point > 0x10FFFF || is_surrogate) {
        return std::nullopt;
    }
    return code_point;
}

/** @brief Strict reader over one document; the first error wins. Local to one parse call, never shared. */
class XmlDocumentReader {
public:
    explicit XmlDocumentReader(std::string_view text) : text_(text) {}

    /** @brief Reads the whole document: prolog, exactly one root element, then only comments and white space. */
    std::optional<XmlElement> read_document() {
        if (text_.starts_with("\xEF\xBB\xBF")) {
            position_ = 3;
        }
        if (!skip_misc_markup(true)) {
            return std::nullopt;
        }
        if (position_ >= text_.size() || text_[position_] != '<') {
            fail("expected the root element");
            return std::nullopt;
        }
        std::optional<XmlElement> root = read_element(1);
        if (!root || !skip_misc_markup(false)) {
            return std::nullopt;
        }
        if (position_ < text_.size()) {
            fail("unexpected content after the root element");
            return std::nullopt;
        }
        return root;
    }

    /** @brief Returns the recorded error. */
    [[nodiscard]] const JunitParseError& error() const { return error_; }

private:
    std::string_view text_;
    std::size_t position_ = 0;
    JunitParseError error_;

    /** @brief Records @p reason at the current line unless an error is already recorded; returns false. */
    bool fail(const std::string& reason) {
        if (error_.reason.empty()) {
            error_.line = count_line(position_);
            error_.reason = reason;
        }
        return false;
    }

    [[nodiscard]] std::size_t count_line(std::size_t offset) const {
        const std::size_t end = std::min(offset, text_.size());
        return 1 + static_cast<std::size_t>(std::count(text_.begin(), text_.begin() + static_cast<long>(end), '\n'));
    }

    [[nodiscard]] bool is_at(std::string_view token) const { return text_.substr(position_).starts_with(token); }

    void skip_spaces() {
        while (position_ < text_.size() && is_xml_space(text_[position_])) {
            ++position_;
        }
    }

    /** @brief Moves past @p terminator, which must follow; returns false with @p what when it never does. */
    bool skip_past(std::string_view terminator, const char* what) {
        const std::size_t end = text_.find(terminator, position_);
        if (end == std::string_view::npos) {
            return fail(std::string("unterminated ") + what);
        }
        position_ = end + terminator.size();
        return true;
    }

    /** @brief Skips white space, comments, processing instructions, and (in the prolog) a simple DOCTYPE. */
    bool skip_misc_markup(bool is_prolog) {
        while (true) {
            skip_spaces();
            if (is_at("<?")) {
                if (!skip_past("?>", "processing instruction"))
                    return false;
            } else if (is_at("<!--")) {
                if (!skip_past("-->", "comment"))
                    return false;
            } else if (is_prolog && is_at("<!DOCTYPE")) {
                const std::size_t end = text_.find('>', position_);
                if (end != std::string_view::npos &&
                    text_.substr(position_, end - position_).find('[') != std::string_view::npos) {
                    return fail("DOCTYPE with an internal subset is not supported");
                }
                if (!skip_past(">", "DOCTYPE"))
                    return false;
            } else {
                return true;
            }
        }
    }

    /** @brief Reads a tag or attribute name; returns "" after recording an error when there is none. */
    std::string read_name() {
        const std::size_t start = position_;
        while (position_ < text_.size() && is_xml_name_character(text_[position_])) {
            ++position_;
        }
        if (position_ == start) {
            fail("expected a name");
        }
        return std::string(text_.substr(start, position_ - start));
    }

    /** @brief Decodes entities and character references in @p raw into @p out_text. */
    bool decode_text(std::string_view raw, std::string& out_text) {
        static const std::pair<std::string_view, char> kPredefinedEntities[] = {
            {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}};
        for (std::size_t index = 0; index < raw.size(); ++index) {
            if (raw[index] != '&') {
                out_text += raw[index];
                continue;
            }
            const std::size_t end = raw.find(';', index);
            if (end == std::string_view::npos || end - index > 12) {
                return fail("'&' must start an entity such as &amp;");
            }
            const std::string_view body = raw.substr(index + 1, end - index - 1);
            const auto predefined = std::find_if(std::begin(kPredefinedEntities), std::end(kPredefinedEntities),
                                                 [body](const auto& entity) { return entity.first == body; });
            if (predefined != std::end(kPredefinedEntities)) {
                out_text += predefined->second;
            } else if (const auto code_point = body.starts_with('#') ? read_character_reference(body) : std::nullopt) {
                append_utf8(*code_point, out_text);
            } else {
                return fail("unknown entity '&" + std::string(body) + ";'");
            }
            index = end;
        }
        return true;
    }

    /** @brief Reads the attributes of a start tag up to (not including) '>' or '/>'. */
    bool read_attributes(XmlElement& element) {
        while (true) {
            skip_spaces();
            if (position_ >= text_.size()) {
                return fail("element <" + element.name + "> is not closed");
            }
            if (is_at(">") || is_at("/>")) {
                return true;
            }
            std::string attribute_name = read_name();
            skip_spaces();
            if (attribute_name.empty() || !is_at("=")) {
                return fail("expected '=' after attribute '" + attribute_name + "'");
            }
            ++position_;
            skip_spaces();
            const char quote = position_ < text_.size() ? text_[position_] : '\0';
            if (quote != '"' && quote != '\'') {
                return fail("expected a quoted value for attribute '" + attribute_name + "'");
            }
            const std::size_t end = text_.find(quote, position_ + 1);
            const std::string_view raw =
                end == std::string_view::npos ? std::string_view() : text_.substr(position_ + 1, end - position_ - 1);
            if (end == std::string_view::npos || raw.find('<') != std::string_view::npos) {
                return fail("unterminated value of attribute '" + attribute_name + "'");
            }
            if (std::any_of(element.attributes.begin(), element.attributes.end(),
                            [&attribute_name](const auto& other) { return other.first == attribute_name; })) {
                return fail("duplicate attribute '" + attribute_name + "'");
            }
            std::string value;
            if (!decode_text(raw, value)) {
                return false;
            }
            position_ = end + 1;
            element.attributes.emplace_back(std::move(attribute_name), std::move(value));
        }
    }

    /** @brief Reads the end tag of @p element; the name must match. */
    bool read_end_tag(const XmlElement& element) {
        position_ += 2;
        const std::string end_name = read_name();
        if (end_name != element.name) {
            return fail("expected </" + element.name + ">, found </" + end_name + ">");
        }
        skip_spaces();
        if (!is_at(">")) {
            return fail("expected '>' to close </" + end_name + ">");
        }
        ++position_;
        return true;
    }

    /** @brief Reads the content of @p element after its start tag, through its end tag. */
    bool read_content(XmlElement& element, std::size_t depth) {
        while (true) {
            if (position_ >= text_.size()) {
                return fail("element <" + element.name + "> (line " + std::to_string(element.line) + ") is not closed");
            }
            if (is_at("</")) {
                return read_end_tag(element);
            }
            if (is_at("<!--")) {
                if (!skip_past("-->", "comment"))
                    return false;
            } else if (is_at("<![CDATA[")) {
                const std::size_t start = position_ + 9;
                if (!skip_past("]]>", "CDATA section"))
                    return false;
                element.text += text_.substr(start, position_ - 3 - start);
            } else if (is_at("<?")) {
                if (!skip_past("?>", "processing instruction"))
                    return false;
            } else if (is_at("<!")) {
                return fail("unsupported markup '<!' inside <" + element.name + ">");
            } else if (is_at("<")) {
                std::optional<XmlElement> child = read_element(depth + 1);
                if (!child)
                    return false;
                element.children.push_back(std::move(*child));
            } else {
                const std::size_t end = std::min(text_.find('<', position_), text_.size());
                if (!decode_text(text_.substr(position_, end - position_), element.text))
                    return false;
                position_ = end;
            }
        }
    }

    /** @brief Reads one element starting at '<'. */
    std::optional<XmlElement> read_element(std::size_t depth) {
        if (depth > kMaximumNestingDepth) {
            fail("elements are nested more than " + std::to_string(kMaximumNestingDepth) + " levels deep");
            return std::nullopt;
        }
        XmlElement element;
        element.line = count_line(position_);
        ++position_;
        element.name = read_name();
        if (element.name.empty() || !read_attributes(element)) {
            return std::nullopt;
        }
        if (is_at("/>")) {
            position_ += 2;
            return element;
        }
        ++position_;  // '>'
        if (!read_content(element, depth)) {
            return std::nullopt;
        }
        return element;
    }
};

/** @brief Removes leading and trailing white space. */
std::string_view trim_xml_space(std::string_view text) {
    while (!text.empty() && is_xml_space(text.front()))
        text.remove_prefix(1);
    while (!text.empty() && is_xml_space(text.back()))
        text.remove_suffix(1);
    return text;
}

/** @brief Describes a `<failure>`, `<error>`, or `<skipped>` element: its message, then its text when different. */
std::string describe_result_element(const XmlElement& element, std::string_view fallback) {
    const std::string_view message = trim_xml_space(element.find_attribute("message"));
    const std::string_view text = trim_xml_space(element.text);
    if (message.empty() && text.empty()) {
        return std::string(fallback);
    }
    if (message.empty() || text.empty() || message == text) {
        return std::string(message.empty() ? text : message);
    }
    return std::string(message) + "\n" + std::string(text);
}

/** @brief Tells whether a testcase without result elements was not run, by the `status` / `result` attributes. */
bool is_marked_not_run(const XmlElement& test_case) {
    const std::string_view status = test_case.find_attribute("status");
    const std::string_view result = test_case.find_attribute("result");
    return status == "notrun" || status == "disabled" || status == "skipped" || result == "skipped" ||
           result == "suppressed";
}

/** @brief Converts one `<testcase>` element; returns nullopt with @p out_error set when it has no name. */
std::optional<JunitTestCase> convert_test_case(const XmlElement& element, JunitParseError& out_error) {
    JunitTestCase test_case;
    test_case.name = std::string(element.find_attribute("name"));
    if (test_case.name.empty()) {
        out_error = JunitParseError{element.line, "<testcase> needs a non-empty name attribute"};
        return std::nullopt;
    }
    test_case.class_name = std::string(element.find_attribute("classname"));
    test_case.elapsed_ms = convert_junit_seconds_to_milliseconds(element.find_attribute("time"));
    std::vector<std::string> failures;
    std::string skip_message;
    bool is_skipped = false;
    for (const XmlElement& child : element.children) {
        if (child.name == "failure") {
            failures.push_back(describe_result_element(child, "failed"));
        } else if (child.name == "error") {
            failures.push_back("error: " + describe_result_element(child, "unexpected error"));
        } else if (child.name == "skipped") {
            is_skipped = true;
            skip_message = describe_result_element(child, "skipped");
        }
    }
    if (!failures.empty()) {
        test_case.outcome = PRK_OUTCOME_FAILED;
        for (const std::string& failure : failures) {
            test_case.message += (test_case.message.empty() ? "" : "\n") + failure;
        }
    } else if (is_skipped || is_marked_not_run(element)) {
        test_case.outcome = PRK_OUTCOME_SKIPPED;
        test_case.message = is_skipped ? skip_message : "not run";
    }
    return test_case;
}

/** @brief Appends the test cases of suite @p suite (and of its nested suites) to @p out_cases. */
bool collect_suite_test_cases(const XmlElement& suite, std::vector<JunitTestCase>& out_cases,
                              JunitParseError& out_error) {
    for (const XmlElement& child : suite.children) {
        if (child.name == "testsuite" || child.name == "testsuites") {
            if (!collect_suite_test_cases(child, out_cases, out_error))
                return false;
        } else if (child.name == "testcase") {
            std::optional<JunitTestCase> test_case = convert_test_case(child, out_error);
            if (!test_case)
                return false;
            out_cases.push_back(std::move(*test_case));
        }
    }
    return true;
}

}  // namespace

std::optional<std::vector<JunitTestCase>> parse_junit_report(std::string_view text, JunitParseError& out_error) {
    out_error = JunitParseError{};
    const std::string normalized_text = normalize_xml_line_ends(text);
    XmlDocumentReader reader(normalized_text);
    const std::optional<XmlElement> root = reader.read_document();
    if (!root) {
        out_error = reader.error();
        return std::nullopt;
    }
    if (root->name != "testsuites" && root->name != "testsuite") {
        out_error =
            JunitParseError{root->line, "expected <testsuites> or <testsuite> as the root, found <" + root->name + ">"};
        return std::nullopt;
    }
    std::vector<JunitTestCase> test_cases;
    if (!collect_suite_test_cases(*root, test_cases, out_error)) {
        return std::nullopt;
    }
    return test_cases;
}

std::string format_junit_test_case_name(const JunitTestCase& test_case) {
    if (test_case.class_name.empty() || test_case.class_name == test_case.name) {
        return test_case.name;
    }
    return test_case.class_name + "." + test_case.name;
}

std::uint64_t convert_junit_seconds_to_milliseconds(std::string_view seconds) {
    const std::string_view trimmed = trim_xml_space(seconds);
    const std::size_t point = trimmed.find('.');
    const std::string_view whole = trimmed.substr(0, point);
    const std::string_view fraction = point == std::string_view::npos ? std::string_view() : trimmed.substr(point + 1);
    const auto is_all_digits = [](std::string_view part) {
        return std::all_of(part.begin(), part.end(), [](char digit) { return digit >= '0' && digit <= '9'; });
    };
    if ((whole.empty() && fraction.empty()) || whole.size() > 9 || !is_all_digits(whole) || !is_all_digits(fraction)) {
        return 0;
    }
    std::uint64_t milliseconds = 0;
    for (const char digit : whole) {
        milliseconds = milliseconds * 10 + static_cast<std::uint64_t>(digit - '0');
    }
    milliseconds *= 1000;
    for (std::size_t index = 0; index < 3; ++index) {
        const std::uint64_t scale = index == 0 ? 100 : (index == 1 ? 10 : 1);
        milliseconds += index < fraction.size() ? static_cast<std::uint64_t>(fraction[index] - '0') * scale : 0;
    }
    return milliseconds + (fraction.size() > 3 && fraction[3] >= '5' ? 1 : 0);
}

}  // namespace prk
