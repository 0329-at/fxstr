// p4: non-constexpr wrappers around the runtime paths, compiled to an object file so
// that the generated code can be measured and disassembled.
#include <fixed_string.hpp>

#include <cstddef>
#include <functional>
#include <string_view>

using fs8 = fxstr::fixed_string<8>;

bool eq(const fs8& a, const fs8& b) { return a == b; }
bool lt(const fs8& a, const fs8& b) { return a < b; }
std::size_t find_ch(const fs8& a) { return a.find('x'); }
std::size_t find_str(const fs8& a, const fs8& b) { return a.find(b); }
bool sw(const fs8& a, std::string_view p) { return a.starts_with(p); }
std::size_t hash_of(const fs8& a) { return std::hash<fs8>{}(a); }
bool chk(const fs8& a, std::size_t i) { return a[i] == 'q'; }
