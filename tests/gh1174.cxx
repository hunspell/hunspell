// Regression for issue #1174: removing a word must forbid the entries that
// adding it creates, so that excluding a word never makes it correct.
#include <cstdio>
#include <string>
#include "../src/hunspell/hunspell.hxx"

static int failures = 0;

static void check(Hunspell& h, const char* name, const std::string& word, bool expected) {
  if (h.spell(word) != expected) {
    fprintf(stderr, "FAIL (%s): spell(%s) should be %s\n", name, word.c_str(), expected ? "true" : "false");
    ++failures;
  }
}

int main(int argc, char** argv) {
  if (argc < 2)
    return 1;
  std::string base(argv[1]);
  std::string dic = base + ".dic";

  // gh1174.aff: SET UTF-8, WORDCHARS ', IGNORE '
  {
    // excluding a mixed-case word the dictionary doesn't have
    Hunspell h((base + ".aff").c_str(), dic.c_str());
    h.remove("fooBar");
    check(h, "absent mixed case", "fooBar", false);
    check(h, "absent mixed case", "FOOBAR", false);
    check(h, "absent mixed case", "foo", true);
    h.add("fooBar");
    check(h, "absent mixed case re-added", "fooBar", true);
    check(h, "absent mixed case re-added", "FOOBAR", true);
  }
  {
    // excluding a mixed-case word that was added earlier
    Hunspell h((base + ".aff").c_str(), dic.c_str());
    h.add("fooBar");
    check(h, "added mixed case", "FOOBAR", true);
    h.remove("fooBar");
    check(h, "added mixed case", "fooBar", false);
    check(h, "added mixed case", "FOOBAR", false);
  }
  {
    // excluding a word containing IGNORE characters
    Hunspell h((base + ".aff").c_str(), dic.c_str());
    h.remove("zor'ble");
    check(h, "absent ignored chars", "zor'ble", false);
    check(h, "absent ignored chars", "zorble", false);
    h.add("zor'ble");
    check(h, "absent ignored chars re-added", "zor'ble", true);
    h.remove("zor'ble");
    check(h, "added ignored chars", "zor'ble", false);
  }

  // gh1174_cp.aff: SET UTF-8, COMPLEXPREFIXES
  {
    Hunspell h((base + "_cp.aff").c_str(), dic.c_str());
    check(h, "complexprefixes", "foo", true);
    h.remove("zorble");
    check(h, "absent complexprefixes", "zorble", false);
    h.add("zorble");
    check(h, "absent complexprefixes re-added", "zorble", true);
    h.remove("zorble");
    check(h, "added complexprefixes", "zorble", false);
    h.remove("foo");
    check(h, "dictionary word complexprefixes", "foo", false);
  }

  return failures ? 1 : 0;
}
