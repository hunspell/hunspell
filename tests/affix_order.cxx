// Loading an .aff file with many affix rules that share an append string
// (or form a prefix chain) used to take quadratic time in the affix tree
// insertion and in process_pfx_order()/process_sfx_order().  Generate such
// a file, load it, and check that the derived words are still recognised.
#include <cstdio>
#include <fstream>
#include <string>
#include "../src/hunspell/hunspell.hxx"

int main() {
  const std::string aff_path = "affix_order_test.aff";
  const std::string dic_path = "affix_order_test.dic";
  const int rules = 4000;
  const std::string append(60, 'a');
  {
    std::ofstream aff(aff_path);
    aff << "SET UTF-8\nFLAG num\n";
    for (int i = 1; i <= rules; i++)
      aff << "SFX " << i << " Y 1\nSFX " << i << " 0 " << append << " .\n";
    for (int i = 1; i <= rules; i++)
      aff << "PFX " << (rules + i) << " Y 1\nPFX " << (rules + i) << " 0 "
          << append << " .\n";
    // a prefix chain of suffixes: a, aa, aaa, ...
    for (int i = 1; i <= 50; i++)
      aff << "SFX " << (2 * rules + i) << " Y 1\nSFX " << (2 * rules + i)
          << " 0 " << std::string(i, 'b') << " .\n";
    std::ofstream dic(dic_path);
    dic << "2\nhello/1," << (rules + 1) << "," << (2 * rules + 50)
        << "\nworld\n";
  }

  int failures = 0;
  {
    Hunspell h(aff_path.c_str(), dic_path.c_str());
    if (!h.spell(std::string("hello")))
      failures++;
    if (!h.spell("hello" + append))
      failures++;
    if (!h.spell(append + "hello"))
      failures++;
    if (!h.spell("hello" + std::string(50, 'b')))
      failures++;
    if (h.spell("hello" + std::string(51, 'b')))
      failures++;
    if (h.spell(std::string("helloo")))
      failures++;
  }
  std::remove(aff_path.c_str());
  std::remove(dic_path.c_str());
  if (failures) {
    fprintf(stderr, "FAIL: affix_order (%d checks)\n", failures);
    return 1;
  }
  fprintf(stdout, "PASS: affix_order\n");
  return 0;
}
