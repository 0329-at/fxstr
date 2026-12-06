// Differential tests: the searching helpers must agree with std::string_view on every
// input, including empty strings, empty needles and positions past the end.
//
// The texts are generated from a fixed seed, so a failure is reproducible: the sample
// number and the texts involved are part of the assertion message.
#include <fixed_string.hpp>

#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <string_view>

namespace {

constexpr std::string_view alphabet = "abc./ ";

std::uint32_t next_random(std::uint32_t& state) {
    state = state * 1664525U + 1013904223U;
    return state >> 16;
}

std::string random_text(std::uint32_t& state, std::size_t length) {
    std::string text;
    text.reserve(length);
    for (std::size_t i = 0; i < length; ++i) {
        text.push_back(alphabet[next_random(state) % alphabet.size()]);
    }
    return text;
}

// compare() only promises the sign of the result, not its magnitude.
constexpr int sign_of(int value) { return (value > 0) - (value < 0); }

template <std::size_t N>
void check_against_string_view(const std::string& text, int sample) {
    const fxstr::fixed_string<N> actual(text.begin(), text.end());
    const std::string_view expected(text);
    ASSERT_EQ(actual.size(), expected.size()) << "sample " << sample << " text '" << text << "'";

    // Every substring, empty included, as a needle at every position.
    for (std::size_t first = 0; first <= expected.size(); ++first) {
        for (std::size_t last = first; last <= expected.size(); ++last) {
            const std::string_view needle = expected.substr(first, last - first);
            for (std::size_t pos = 0; pos <= expected.size() + 1; ++pos) {
                EXPECT_EQ(actual.find(needle, pos), expected.find(needle, pos))
                    << "sample " << sample << " find('" << needle << "', " << pos << ") on '"
                    << text << "'";
                EXPECT_EQ(actual.rfind(needle, pos), expected.rfind(needle, pos))
                    << "sample " << sample << " rfind('" << needle << "', " << pos << ") on '"
                    << text << "'";
            }
            EXPECT_EQ(actual.starts_with(needle), expected.starts_with(needle))
                << "sample " << sample << " starts_with('" << needle << "') on '" << text << "'";
            EXPECT_EQ(actual.ends_with(needle), expected.ends_with(needle))
                << "sample " << sample << " ends_with('" << needle << "') on '" << text << "'";
            EXPECT_EQ(actual.contains(needle), expected.find(needle) != std::string_view::npos)
                << "sample " << sample << " contains('" << needle << "') on '" << text << "'";
            // compare only has to return a negative value, zero or a positive value; the
            // magnitude is unspecified, so compare the signs and not the exact numbers.
            EXPECT_EQ(sign_of(actual.compare(needle)), sign_of(expected.compare(needle)))
                << "sample " << sample << " compare('" << needle << "') on '" << text << "'";
        }
    }

    // Every character of the alphabet, also with positions past the end.
    for (const char ch : alphabet) {
        for (std::size_t pos = 0; pos <= expected.size() + 1; ++pos) {
            EXPECT_EQ(actual.find(ch, pos), expected.find(ch, pos))
                << "sample " << sample << " find('" << ch << "', " << pos << ") on '" << text
                << "'";
            EXPECT_EQ(actual.rfind(ch, pos), expected.rfind(ch, pos))
                << "sample " << sample << " rfind('" << ch << "', " << pos << ") on '" << text
                << "'";
        }
        EXPECT_EQ(actual.contains(ch), expected.find(ch) != std::string_view::npos)
            << "sample " << sample << " contains('" << ch << "') on '" << text << "'";
    }
}

void check_sample(const std::string& text, int sample) {
    switch (text.size()) {
#define FXSTR_CASE(n)                                                                              \
    case n:                                                                                        \
        check_against_string_view<n>(text, sample);                                                \
        break;
        FXSTR_CASE(0)
        FXSTR_CASE(1)
        FXSTR_CASE(2)
        FXSTR_CASE(3)
        FXSTR_CASE(4)
        FXSTR_CASE(5)
        FXSTR_CASE(6)
        FXSTR_CASE(7)
        FXSTR_CASE(8)
        FXSTR_CASE(9)
        FXSTR_CASE(10)
        FXSTR_CASE(11)
        FXSTR_CASE(12)
#undef FXSTR_CASE
    default:
        FAIL() << "unexpected length " << text.size();
    }
}

}  // namespace

TEST(SearchDifferential, MatchesStringViewOnRandomText) {
    std::uint32_t state = 0x5eed1234U;
    for (int sample = 0; sample < 250; ++sample) {
        const std::size_t length = next_random(state) % 13;
        check_sample(random_text(state, length), sample);
    }
}

TEST(SearchDifferential, MatchesStringViewOnLongText) {
    const std::string text =
        "The quick brown fox jumps over the lazy dog. The quick brown fox jumps over it again.";
    check_against_string_view<85>(text, -1);
}
