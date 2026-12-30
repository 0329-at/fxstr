# SPDX-License-Identifier: LicenseRef-MITNC-1.1
# Rights-Reserved: TDM reserved under EU 2019/790 Art. 4(3), subject to LICENSE
# Negative compile tests: every snippet below is a misuse that the library must reject.
# The configure step fails when one of them compiles, which keeps the diagnostics enforced.
cmake_minimum_required(VERSION 3.20)
project(fxstr_negative_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CheckCXXSourceCompiles)
set(FXSTR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
    CACHE PATH "Directory that contains fixed_string.hpp")
set(CMAKE_REQUIRED_INCLUDES "${FXSTR_INCLUDE_DIR}")

if(MSVC)
    set(CMAKE_REQUIRED_FLAGS "/std:c++20 /EHsc")
else()
    set(CMAKE_REQUIRED_FLAGS "-std=c++20")
endif()

# A snippet that compiles is a failure: the library accepted something it should reject.
function(fxstr_expect_failure name)
    cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
    check_cxx_source_compiles("${ARG_SOURCES}" ${name}_COMPILED)
    if(${name}_COMPILED)
        message(FATAL_ERROR "[${name}] compiled, but it must be rejected:\n${ARG_SOURCES}")
    endif()
    message(STATUS "[${name}] rejected as expected")
endfunction()

# A literal whose extent is not exactly N + 1 cannot initialize fixed_string<N>.
fxstr_expect_failure(FXSTR_LITERAL_LENGTH SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<4> text = "abc";
    static_assert(text.size() == 4);
}
]=])

# substr<Pos>() past the end is rejected at compile time.
fxstr_expect_failure(FXSTR_SUBSTR_PAST_END SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<3> text = "abc";
    constexpr auto part = text.substr<4>();
}
]=])

# A Count that reaches past the end of the string is rejected.
fxstr_expect_failure(FXSTR_SUBSTR_RANGE_PAST_END SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<5> text = "hello";
    constexpr auto part = text.substr<2, 4>();
}
]=])

# A Count large enough to wrap Pos + Count is rejected too; the check must not overflow.
fxstr_expect_failure(FXSTR_SUBSTR_COUNT_OVERFLOW SOURCES [=[
#include <fixed_string.hpp>
#include <cstddef>
int main() {
    constexpr fxstr::fixed_string<5> text = "hello";
    constexpr auto part = text.substr<1, static_cast<std::size_t>(-1)>();
}
]=])

# Different character types do not compare or concatenate.
fxstr_expect_failure(FXSTR_MIXED_CHARACTER_TYPES SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr fxstr::fixed_wstring<1> wide = L"b";
    constexpr bool equal = narrow == wide;
}
]=])

# char8_t has no standard character stream; the dedicated overload explains it.
fxstr_expect_failure(FXSTR_CHAR8_STREAM SOURCES [=[
#include <fixed_string.hpp>
#include <iostream>
int main() {
    std::cout << fxstr::fixed_u8string<2>{u8"ab"};
}
]=])

# char16_t has no standard character stream either.
fxstr_expect_failure(FXSTR_CHAR16_STREAM SOURCES [=[
#include <fixed_string.hpp>
#include <iostream>
int main() {
    std::cout << fxstr::fixed_u16string<2>{u"ab"};
}
]=])

# The iterator constructor only accepts iterators over the same character type.
fxstr_expect_failure(FXSTR_ITERATOR_VALUE_MISMATCH SOURCES [=[
#include <fixed_string.hpp>
#include <vector>
int main() {
    const std::vector<int> source{1, 2};
    fxstr::fixed_string<2> text(source.begin(), source.end());
}
]=])

# concat() with no arguments cannot deduce the character type.
fxstr_expect_failure(FXSTR_CONCAT_EMPTY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr auto text = fxstr::concat();
}
]=])

# concat() rejects mixed character types.
fxstr_expect_failure(FXSTR_CONCAT_MIXED_CHARACTER_TYPES SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr fxstr::fixed_wstring<1> wide = L"b";
    constexpr auto text = fxstr::concat(narrow, wide);
}
]=])

# concat() rejects a character array that is not NUL-terminated.
fxstr_expect_failure(FXSTR_CONCAT_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto text = fxstr::concat(narrow, bad);
}
]=])

# concat() rejects an array whose element type is not a supported character type.
fxstr_expect_failure(FXSTR_CONCAT_NON_CHARACTER_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr int values[3] = {1, 2, 0};
    constexpr auto text = fxstr::concat(values);
}
]=])

# concat() rejects an unsigned char array: unsigned char is not one of the supported
# character types (char, wchar_t, char8_t, char16_t, char32_t).
fxstr_expect_failure(FXSTR_CONCAT_UNSIGNED_CHAR_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr unsigned char values[2] = {7, 0};
    constexpr auto text = fxstr::concat(values);
}
]=])

# concat() rejects a fixed_string whose character type is not a supported character type.
fxstr_expect_failure(FXSTR_CONCAT_NON_CHARACTER_FIXED_STRING SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::basic_fixed_string<int, 2> values{1, 2};
    constexpr auto text = fxstr::concat(values);
}
]=])

# Literal construction, concatenation and comparison reject arrays without a terminator
# instead of silently dropping or reading past the final character.
fxstr_expect_failure(FXSTR_LITERAL_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr char bad[4] = {'a', 'b', 'c', 'd'};
    constexpr fxstr::fixed_string<3> text(bad);
}
]=])

fxstr_expect_failure(FXSTR_PLUS_LITERAL_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> left = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto text = left + bad;
}
]=])

fxstr_expect_failure(FXSTR_LITERAL_PLUS_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> right = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto text = bad + right;
}
]=])

fxstr_expect_failure(FXSTR_COMPARE_LITERAL_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> left = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr bool same = left == bad;
}
]=])

fxstr_expect_failure(FXSTR_SPACESHIP_LITERAL_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> left = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto order = left <=> bad;
}
]=])

# Operations whose overloads are consteval reject runtime operands.
fxstr_expect_failure(FXSTR_RUNTIME_COMPARE_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    return text == "abc" ? 0 : 1;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_PLUS_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    auto joined = text + "d";
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_CONCAT_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    auto joined = fxstr::concat(text, "d");
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_REVERSED_COMPARE_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    return "abc" == text ? 0 : 1;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_NOT_EQUAL_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    return text != "abc" ? 0 : 1;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_LESS_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    return text < "abd" ? 0 : 1;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_REVERSED_LESS_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    return "abb" < text ? 0 : 1;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_SPACESHIP_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    auto order = text <=> "abc";
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_REVERSED_PLUS_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    auto joined = "d" + text;
}
]=])

fxstr_expect_failure(FXSTR_RUNTIME_REVERSED_CONCAT_LITERAL SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    auto joined = fxstr::concat("d", text);
}
]=])

fxstr_expect_failure(FXSTR_CONSTEVAL_LITERAL_FROM_RUNTIME_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    char source[4] = "abc";
    fxstr::fixed_string<3> text(source);
}
]=])

fxstr_expect_failure(FXSTR_CONSTEVAL_COMPARE_RUNTIME_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text = "abc";
    char source[4] = "abc";
    return text == source ? 0 : 1;
}
]=])
