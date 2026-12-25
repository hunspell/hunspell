// A surrogate half is not valid UTF-8, so u8_u16 must decode one as U+FFFD,
// the way it already decodes an overlong sequence, instead of letting it
// through as a code point that u16_u8 writes back out as invalid UTF-8.
#include <cstdio>
#include <string>
#include <vector>
#include "../src/hunspell/csutil.hxx"

static int failures = 0;

static void check(const char* name, const std::string& in, unsigned short expected) {
  std::vector<w_char> out;
  int n = u8_u16(out, in);
  unsigned short got = n == 1 ? static_cast<unsigned short>((out[0].h << 8) | out[0].l) : 0;
  if (n != 1 || got != expected) {
    fprintf(stderr, "FAIL (%s): decoded %d character(s), first U+%04X, expected one U+%04X\n", name, n, got, expected);
    ++failures;
  }
}

int main() {
  // the first and the last code point of the surrogate range
  check("high surrogate", "\xED\xA0\x80", 0xfffd);
  check("low surrogate", "\xED\xBF\xBF", 0xfffd);
  // an overlong sequence stays rejected, a valid character stays untouched
  check("overlong", "\xE0\x80\x80", 0xfffd);
  check("euro sign", "\xE2\x82\xAC", 0x20ac);

  return failures ? 1 : 0;
}
