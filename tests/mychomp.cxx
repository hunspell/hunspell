// mychomp strips every trailing CR and LF: after getline has taken the LF
// off a CR CR LF ending, the word still ends in two CRs and both must go.
// It must not strip a CR that is merely the penultimate character: "a\rX"
// has no line ending, so the final X is part of the line and has to survive.
#include <cstdio>
#include <string>
#include "../src/hunspell/csutil.hxx"

static int failures = 0;

static void check(const char* name, const std::string& in,
                  const std::string& expected) {
  std::string got = in;
  mychomp(got);
  if (got != expected) {
    fprintf(stderr, "FAIL (%s): got %zu bytes, expected %zu bytes\n", name,
            got.size(), expected.size());
    ++failures;
  }
}

int main() {
  check("CR before last char", "a\rX", "a\rX");
  check("CRLF", "a\r\n", "a");
  check("LF", "a\n", "a");
  check("CR", "ab\r", "ab");
  check("double CR", "a\r\r", "a");
  check("CR CR LF", "a\r\r\n", "a");
  check("no ending", "abc", "abc");
  check("only CRLF", "\r\n", "");
  return failures ? 1 : 0;
}
