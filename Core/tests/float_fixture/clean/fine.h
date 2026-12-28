// A comment may say float, 4.2 m/s, 0x1p-3 or #include <cmath>.
#include <cstdint>
inline const char* Unit() { return "double 1.5 // \" float"; }
inline char Quote() { return '"'; }
inline int floating_count(int doubled) { return doubled + 0x1E5 + 1'000; }
