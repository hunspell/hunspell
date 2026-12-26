// ngsuggest sees words added or removed after an earlier suggest()
#include <algorithm>
#include <cstdio>
#include <string>
#include <vector>
#include "../src/hunspell/hunspell.hxx"

static int failures = 0;

static bool suggests(Hunspell& h, const std::string& word, const std::string& expected) {
  const std::vector<std::string> sugs = h.suggest(word);
  return std::find(sugs.begin(), sugs.end(), expected) != sugs.end();
}

static void check(bool ok, const char* name, const char* what) {
  if (!ok) {
    fprintf(stderr, "FAIL (%s): %s\n", name, what);
    ++failures;
  }
}

// two edits from telephone / magnificent: only ngsuggest finds them
static void suggest_first(Hunspell& h, const char* name) {
  check(suggests(h, "telefone", "telephone"), name, "no n-gram suggestion");
  check(!suggests(h, "magnifficant", "magnificent"), name, "suggested before added");
}

int main(int argc, char** argv) {
  if (argc < 2)
    return 1;
  std::string base(argv[1]);
  const std::string aff = base + ".aff";
  const std::string dic = base + ".dic";
  const std::string dic2 = base + "2.dic";

  {
    Hunspell h(aff.c_str(), dic.c_str());
    suggest_first(h, "add");
    check(h.add("magnificent") == 0, "add", "add failed");
    check(suggests(h, "magnifficant", "magnificent"), "add", "added word not suggested");
  }
  {
    Hunspell h(aff.c_str(), dic.c_str());
    suggest_first(h, "add_with_flags");
    check(h.add_with_flags("magnificent", "") == 0, "add_with_flags", "add_with_flags failed");
    check(suggests(h, "magnifficant", "magnificent"), "add_with_flags", "added word not suggested");
  }
  {
    // example needs affix flags: telephone/S
    Hunspell h(aff.c_str(), dic.c_str());
    suggest_first(h, "add_with_affix");
    check(h.add_with_affix("magnificent", "telephone") == 0, "add_with_affix", "add_with_affix failed");
    check(suggests(h, "magnifficant", "magnificent"), "add_with_affix", "added word not suggested");
  }
  {
    Hunspell h(aff.c_str(), dic.c_str());
    suggest_first(h, "remove");
    check(h.add("magnificent") == 0, "remove", "add failed");
    check(suggests(h, "magnifficant", "magnificent"), "remove", "added word not suggested");
    check(h.remove("magnificent") == 0, "remove", "remove failed");
    check(!suggests(h, "magnifficant", "magnificent"), "remove", "removed word still suggested");
    check(h.add("magnificent") == 0, "remove", "re-add failed");
    check(suggests(h, "magnifficant", "magnificent"), "remove", "re-added word not suggested");
  }
  {
    Hunspell h(aff.c_str(), dic.c_str());
    suggest_first(h, "add_dic");
    check(h.add_dic(dic2.c_str()) == 0, "add_dic", "add_dic failed");
    check(suggests(h, "magnifficant", "magnificent"), "add_dic", "word from added dictionary not suggested");
  }

  return failures ? 1 : 0;
}
