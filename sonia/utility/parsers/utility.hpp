//  Sonia.one framework (c) by Alexander A Pototskiy
//  Sonia.one is licensed under the terms of the Open Source GPL 3.0 license.
//  For a license to use the Sonia.one software under conditions other than those described here, please contact me at admin@sonia.one

#pragma once

#include <sstream>
#include <functional>

#include <boost/assert.hpp>
#include <boost/exception/diagnostic_information.hpp>

#include "sonia/cstdint.hpp"
#include "sonia/exceptions.hpp"
#include "sonia/iterator_traits.hpp"
#include "sonia/utility/algorithm/copy.hpp"

namespace sonia::parsers {

template <typename IteratorT>
bool valid(IteratorT const& it) noexcept
{
    return !empty(it);
}

template <typename IteratorT>
bool valid(IteratorT const& b, IteratorT const& e) noexcept
{
    return b != e;
}

inline bool is_alpha(int c) noexcept
{
    return (c >= 0x41 && c <= 0x5A) || (c >= 0x61 && c <= 0x7A); // A-Z || a-z
}

inline bool is_digit(int c) noexcept
{
    return (c >= 0x30 && c <= 0x39); // 0-9
}

inline bool is_hexdigit(int c) noexcept
{
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

template <typename CharT, class TraitsT>
inline bool is_character_from(CharT c, basic_string_view<CharT, TraitsT> s)
{
    for (CharT tc : s) {
        if (TraitsT::eq(c, tc)) {
            return true;
        }
    }
    return false;
}

template <typename IteratorT>
inline bool alpha(IteratorT & b)
{
    if (is_alpha(*b)) { // A-Z || a-z
        ++b;
        return true;
    }
    return false;
}

template <typename IteratorT>
inline bool digit(IteratorT & b)
{
    if (is_digit(*b)) { // 0-9
        ++b;
        return true;
    }
    return false;
}

template <typename IteratorT>
inline bool character(IteratorT & b, char c)
{
    if (*b != c) return false;
    ++b;
    return true;
}

template <typename IteratorT, typename CharT, class TraitsT>
inline bool character_from(IteratorT & b, basic_string_view<CharT, TraitsT> s)
{
    if (is_character_from(*b, s)) {
        ++b;
        return true;
    }
    return false;
}

template <typename IteratorT>
inline bool string(IteratorT & b, IteratorT const& e, string_view s)
{
    IteratorT it = b;
    for (auto sit = s.begin(), seit = s.end(); sit != seit;) {
        if (*it != *sit) return false;
        ++it; ++sit;
        if (!valid(it, e)) {
            if (sit != seit) return false;
            break;
        }
    }
    b = it;
    return true;
}

template <typename IteratorT>
inline bool hexdig(IteratorT & b)
{
    if (!is_hexdigit(*b)) return false;
    ++b;
    return true;
}

template <typename TokT>
auto token_rule(TokT tok) { return [tok](auto & it) -> bool { return it->id == tok; }; }

template <class ClassT, typename IteratorT>
auto method_rule(ClassT const* p, bool (ClassT::* m)(IteratorT &) const)
{
    return std::bind(m, p, std::placeholders::_1);
}

template <class IteratorT, typename ... RuleFtorTs>
bool rule(IteratorT &b, RuleFtorTs && ... ftors)
{
    IteratorT pin = b;
    auto elemft = [&pin](auto const& ftor) -> bool { if (valid(pin) && ftor(pin)) { ++pin; return true; } return false; };
    if ((elemft(ftors) && ...)) {
        b = pin;
        return true;
    }
    return false;
}

template <typename IteratorT, typename FunctorT>
bool star(IteratorT & b, IteratorT const& e, FunctorT const& ftor)
{
    while (valid(b, e) && ftor(b, e));
    return true;
}

template <typename IteratorT, typename FunctorT>
bool star(IteratorT & b, FunctorT const& ftor)
{
    while (valid(b) && ftor(b));
    return true;
}

template <typename IteratorT, typename FunctorT>
bool plus(IteratorT & b, IteratorT const& e, FunctorT const& ftor)
{
    if (!valid(b, e) || !ftor(b, e)) return false;
    while (valid(b, e) && ftor(b, e));
    return true;
}

template <typename IteratorT, typename FunctorT>
bool plus(IteratorT & b, FunctorT const& ftor)
{
    if (!valid(b) || !ftor(b)) return false;
    while (valid(b) && ftor(b));
    return true;
}

template <typename CharT>
uint8_t get_hexdigit(CharT c) noexcept
{
    if (c >= '0' && c <= '9') return (uint8_t)(c - '0');
    else if (c >= 'a' && c <= 'f') return (uint8_t)(c - 'a' + 10);
    else if (c >= 'A' && c <= 'F') return (uint8_t)(c - 'A' + 10);
    else return 0xff;
}

template <typename IteratorT, typename IntegerT>
bool hexinteger(IteratorT & b, IteratorT const& e, unsigned int mindigits, unsigned int maxdigits, IntegerT& result) noexcept
{
    IteratorT pos = b;
    using char_type = iterator_value_t<IteratorT>;
    result = 0;
    unsigned int dc = 0;
    for (; pos != e && dc < maxdigits; ++pos, ++dc) {
        const char_type c0 = *pos;
        uint8_t v = get_hexdigit(c0);
        if (v != 0xff) {
            result = result * 16 + v;
        } else {
            break;
        }
    }
    if (dc < mindigits) {
        return false;
    }
    b = pos;
    return true;
}

template <typename IteratorT, typename IntegerT>
unsigned int integer(IteratorT & b, IteratorT const& e, unsigned int mindigits, unsigned int maxdigits, IntegerT& result) noexcept
{
    IteratorT pos = b;
    using char_type = iterator_value_t<IteratorT>;
    result = 0;
    unsigned int dc = 0;
    for (; pos != e && dc < maxdigits; ++pos, ++dc) {
        const char_type c = *pos;
        if (c >= '0' && c <= '9') {
            result = result * 10 + (uint8_t)(c - '0');
        } else {
            break;
        }
    }
    if (dc < mindigits) {
        return 0;
    }
    b = pos;
    return dc;
}

template <typename OutputIteratorT>
void to_utf8(uint32_t uchar, OutputIteratorT & oit)
{
    if (uchar <= 0x007F) {
        *oit = static_cast<char>(uchar); ++oit;
    } else if (uchar <= 0x07FF) {
        const char c1 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        *oit = static_cast<char>((uchar & 0x1F) | 0xC0); ++oit;
        *oit = c1; ++oit;
    } else if ( uchar <= 0xFFFF ) {
        const char c2 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        const char c1 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        *oit = static_cast<char>((uchar & 0x0F) | 0xE0); ++oit;
        *oit = c1; ++oit;
        *oit = c2; ++oit;
    } else if( uchar <= 0x10FFFF ) {
        const char c3 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        const char c2 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        const char c1 = static_cast<char>((uchar & 0x3F) | 0x80); uchar >>= 6;
        *oit = static_cast<char>((uchar & 0x07) | 0xF0); ++oit;
        *oit = c1; ++oit;
        *oit = c2; ++oit;
        *oit = c3; ++oit;
    } else {
        BOOST_THROW_EXCEPTION(exception(fmt("Wrong utf32 character '%#x'") % uchar));
    }
}

template <typename InputIteratorT>
bool to_utf32(InputIteratorT & it, InputIteratorT const& eit, char32_t& result)
{
    char32_t c = *it;
    if (c < 128) {
        result = c;
        ++it;
    } else {
        InputIteratorT tmpit = it;
        ++tmpit;
        if (tmpit == eit) return false;
        char32_t c1 = *tmpit;
        if ((c1 & 0xc0) != 0x80) return false;
        if ((c & 0xe0) == 0xc0) {
            if (c == 0xc1 || c == 0xc0) return false;
            c &= 0x1F; c <<= 6;
            result = c | (c1 & 0x3F);
        } else {
            ++tmpit;
            if (tmpit == eit) return false;
            char32_t c2 = *tmpit;
            if ((c2 & 0xc0) != 0x80) return false;
            if ((c & 0xf0) == 0xe0) { 
                c &= 0x0F; c <<= 6; c |= (c1 & 0x3F);
                c <<= 6;
                result = c | (c2 & 0x3F);
            } else {
                ++tmpit;
                if (tmpit == eit) return false;
                char32_t c3 = *tmpit;
                if ((c3 & 0xc0) != 0x80) return false;
                if ((c & 0xf8) == 0xf0 && c < 0xf5) {
                    c &= 0x07; c <<= 6; c |= (c1 & 0x3F);
                    c <<= 6; c |= (c2 & 0x3F);
                    c <<= 6;
                    result = c | (c3 & 0x3F);
                } else {
                    return false;
                }
            }
        }
        it = ++tmpit;
    }
    return true;
}

template <typename InputIteratorT, typename OutputIteratorT>
void normilize_json_string_aux(InputIteratorT& it, InputIteratorT const& eit, OutputIteratorT& oit)
{
    ++it;
    if (it == eit) throw exception("unexpected end of string");
    char c = *it;
    ++it;
    switch (c) {
    case '"':  *oit = '"'; break;
    case '\'':  *oit = '\''; break;
    case '\\': *oit = '\\'; break;
    case '/': *oit = '/'; break;
    case 'b':  *oit = '\b'; break;
    case 'f':  *oit = '\f'; break;
    case 'n':  *oit = '\n'; break;
    case 'r':  *oit = '\r'; break;
    case 't':  *oit = '\t'; break;
    case 'u': {
        // \uXXXX: a UTF-16 code unit; a high surrogate must be followed by \uXXXX with the low one
        uint32_t utf32char;
        if (!hexinteger(it, eit, 4, 4, utf32char)) throw exception("found wrong \\uXXXX character");
        if (utf32char >= 0xD800 && utf32char <= 0xDBFF) {
            uint32_t low;
            if (it == eit || *it != '\\') throw exception("a high surrogate \\uXXXX without the low one");
            ++it;
            if (it == eit || *it != 'u') throw exception("a high surrogate \\uXXXX without the low one");
            ++it;
            if (!hexinteger(it, eit, 4, 4, low) || low < 0xDC00 || low > 0xDFFF) throw exception("a high surrogate \\uXXXX without the low one");
            utf32char = 0x10000 + ((utf32char - 0xD800) << 10) + (low - 0xDC00);
        } else if (utf32char >= 0xDC00 && utf32char <= 0xDFFF) {
            throw exception("a low surrogate \\uXXXX without the high one");
        }
        to_utf8(utf32char, oit); // advances oit itself
        return;
    }
    default:
        throw exception("unexpected string character");
    }
    ++oit;
}

template <typename InputIteratorT, typename OutputIteratorT>
void normilize_json_string(InputIteratorT it, InputIteratorT const& eit, OutputIteratorT oit)
{
    while (it != eit) {
        char c = *it;
        if (c != '\\') {
            *oit = c;
            ++it; ++oit;
        } else {
            normilize_json_string_aux(it, eit, oit);
        }
    }
}

// The inverse of normilize_json_string: the text of a JSON string literal's inside (no quotes) for
// the bytes [it, eit). `"` and `\` are escaped, the control characters U+0000..U+001F written as
// \b \f \n \r \t or \u00XX; every other byte (UTF-8 sequences included) is copied as is.
template <typename InputIteratorT, typename OutputIteratorT>
OutputIteratorT escape_json_string(InputIteratorT it, InputIteratorT const& eit, OutputIteratorT oit)
{
    static constexpr char hex[] = "0123456789abcdef";
    for (; it != eit; ++it) {
        char c = *it;
        char esc = 0;
        switch (c) {
        case '"':  esc = '"'; break;
        case '\\': esc = '\\'; break;
        case '\b': esc = 'b'; break;
        case '\f': esc = 'f'; break;
        case '\n': esc = 'n'; break;
        case '\r': esc = 'r'; break;
        case '\t': esc = 't'; break;
        default:
            if (static_cast<unsigned char>(c) < 0x20) {
                for (char e : { '\\', 'u', '0', '0', hex[(c >> 4) & 0xf], hex[c & 0xf] }) { *oit = e; ++oit; }
            } else {
                *oit = c; ++oit;
            }
            continue;
        }
        *oit = '\\'; ++oit;
        *oit = esc; ++oit;
    }
    return oit;
}

template <
    template <class> class LexerT,
    template <class, class> class ParserT,
    class ModelT,
    typename IteratorT
>
IteratorT parse(ModelT & model, IteratorT b, IteratorT e)
{
    typedef LexerT<IteratorT> lexer_type;

    lexer_type lexer;
    typename lexer_type::iterator iter = lexer.begin(std::move(b), e), end = lexer.end();

    ParserT<lexer_type, ModelT> parser(model);

    auto print_error_str = [&iter, &end, &e](std::ostream & resultss, std::string const& msg) {
        resultss << "parsing error : "sv;
        std::string tokval;
        if (iter == end) {
            tokval = "end of input"sv;
        } else {
            auto const& tok = *iter;
            tokval = std::string(tok.first, tok.second);
        }
        if (msg.empty()) resultss << "token: '"sv << tokval << "' is not expected"sv;
        else resultss << msg << ", got: '"sv << tokval << "'"sv;
        std::string rest;
        copy_not_more(iter->first, e, std::back_inserter(rest), 150);
        resultss << ", stopped at: \""sv << rest << "\""sv;
    };

    try {
        parser.parse(iter, end);
    } catch (internal_error const& err) {
        std::ostringstream ss;
        print_error_str(ss, err.what());
        ss << "\ncaused by: "sv << ::boost::diagnostic_information(err);
        throw internal_error{ ss.str() };
    } catch (std::exception const& err) {
        std::ostringstream ss;
        print_error_str(ss, err.what());
        throw exception(ss.str());
    }

    if (iter != end) {
        std::string rest;
        copy_not_more(iter->first, e, std::back_inserter(rest), 50);
        throw exception("parser error: unexpected token, stopped at: \"%1%\""_fmt % rest);
    }

    return std::move(iter->first);
}

}
