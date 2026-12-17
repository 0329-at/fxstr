# Negative compile tests: every snippet below is a misuse that the library must reject.
# The configure step fails if one of the snippets compiles, so CI proves that the
# diagnostics (literal length, substring bounds, character type, char8_t streams,
# statically sized ranges and concat part types) are still enforced.
cmake_minimum_required(VERSION 3.20)
project(fxstr_negative_tests LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20 CACHE STRING "C++ standard used for the negative checks")
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

include(CheckCXXSourceCompiles)
set(FXSTR_INCLUDE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../../include"
    CACHE PATH "Directory that contains fixed_string.hpp")
set(CMAKE_REQUIRED_INCLUDES "${FXSTR_INCLUDE_DIR}")

function(fxstr_use_standard standard)
    if(MSVC)
        if(standard GREATER_EQUAL 23)
            set(CMAKE_REQUIRED_FLAGS "/std:c++latest /EHsc" PARENT_SCOPE)
        else()
            set(CMAKE_REQUIRED_FLAGS "/std:c++20 /EHsc" PARENT_SCOPE)
        endif()
    else()
        set(CMAKE_REQUIRED_FLAGS "-std=c++${standard}" PARENT_SCOPE)
    endif()
endfunction()

# A snippet that compiles is a failure: the library accepted something it should reject.
function(fxstr_expect_failure name)
    cmake_parse_arguments(ARG "" "" "SOURCES" ${ARGN})
    check_cxx_source_compiles("${ARG_SOURCES}" ${name}_COMPILED)
    if(${name}_COMPILED)
        message(FATAL_ERROR "[${name}] compiled, but it must be rejected:\n${ARG_SOURCES}")
    endif()
    message(STATUS "[${name}] rejected as expected")
endfunction()

fxstr_use_standard(${CMAKE_CXX_STANDARD})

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
    (void)part;
}
]=])

# Different character types do not compare or concatenate.
fxstr_expect_failure(FXSTR_MIXED_CHARACTER_TYPES SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr fxstr::fixed_wstring<1> wide = L"b";
    (void)(narrow == wide);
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
    (void)text;
}
]=])

# A statically sized range with the wrong size is rejected at compile time (C++23).
if(CMAKE_CXX_STANDARD GREATER_EQUAL 23)
    fxstr_use_standard(23)
    fxstr_expect_failure(FXSTR_FROM_RANGE_ARRAY_MISMATCH SOURCES [=[
#include <array>
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<3> text(std::from_range, std::array<char, 2>{'a', 'b'});
    (void)text;
}
]=])

    # The range constructor only accepts ranges over the same character type.
    fxstr_expect_failure(FXSTR_RANGE_VALUE_MISMATCH SOURCES [=[
#include <array>
#include <fixed_string.hpp>
int main() {
    fxstr::fixed_string<2> text(std::from_range, std::array<int, 2>{1, 2});
    (void)text;
}
]=])
endif()

# concat() with no arguments cannot deduce the character type.
fxstr_expect_failure(FXSTR_CONCAT_EMPTY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr auto text = fxstr::concat();
    (void)text;
}
]=])

# concat() rejects mixed character types.
fxstr_expect_failure(FXSTR_CONCAT_MIXED_CHARACTER_TYPES SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr fxstr::fixed_wstring<1> wide = L"b";
    constexpr auto text = fxstr::concat(narrow, wide);
    (void)text;
}
]=])

# concat() rejects a character array that is not NUL-terminated.
fxstr_expect_failure(FXSTR_CONCAT_UNTERMINATED_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::fixed_string<1> narrow = "a";
    constexpr char bad[2] = {'b', 'c'};
    constexpr auto text = fxstr::concat(narrow, bad);
    (void)text;
}
]=])

# concat() rejects an array whose element type is not a supported character type.
fxstr_expect_failure(FXSTR_CONCAT_NON_CHARACTER_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr int values[3] = {1, 2, 0};
    constexpr auto text = fxstr::concat(values);
    (void)text;
}
]=])

# concat() rejects an unsigned char array: unsigned char is not one of the supported
# character types (char, wchar_t, char8_t, char16_t, char32_t).
fxstr_expect_failure(FXSTR_CONCAT_UNSIGNED_CHAR_ARRAY SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr unsigned char values[2] = {7, 0};
    constexpr auto text = fxstr::concat(values);
    (void)text;
}
]=])

# concat() rejects a fixed_string whose character type is not a supported character type.
fxstr_expect_failure(FXSTR_CONCAT_NON_CHARACTER_FIXED_STRING SOURCES [=[
#include <fixed_string.hpp>
int main() {
    constexpr fxstr::basic_fixed_string<int, 2> values{1, 2};
    constexpr auto text = fxstr::concat(values);
    (void)text;
}
]=])
