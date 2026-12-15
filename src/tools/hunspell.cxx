/* -*- Mode: C++; tab-width: 4; indent-tabs-mode: nil; c-basic-offset: 4 -*- */
/* ***** BEGIN LICENSE BLOCK *****
 * Version: MPL 1.1/GPL 2.0/LGPL 2.1
 *
 * Copyright (C) 2002-2022 Németh László
 *
 * The contents of this file are subject to the Mozilla Public License Version
 * 1.1 (the "License"); you may not use this file except in compliance with
 * the License. You may obtain a copy of the License at
 * http://www.mozilla.org/MPL/
 *
 * Software distributed under the License is distributed on an "AS IS" basis,
 * WITHOUT WARRANTY OF ANY KIND, either express or implied. See the License
 * for the specific language governing rights and limitations under the
 * License.
 *
 * Hunspell is based on MySpell which is Copyright (C) 2002 Kevin Hendricks.
 *
 * Contributor(s): David Einstein, Davide Prina, Giuseppe Modugno,
 * Gianluca Turconi, Simon Brouwer, Noll János, Bíró Árpád,
 * Goldman Eleonóra, Sarlós Tamás, Bencsáth Boldizsár, Halácsy Péter,
 * Dvornik László, Gefferth András, Nagy Viktor, Varga Dániel, Chris Halls,
 * Rene Engelhard, Bram Moolenaar, Dafydd Jones, Harri Pitkänen
 *
 * Alternatively, the contents of this file may be used under the terms of
 * either the GNU General Public License Version 2 or later (the "GPL"), or
 * the GNU Lesser General Public License Version 2.1 or later (the "LGPL"),
 * in which case the provisions of the GPL or the LGPL are applicable instead
 * of those above. If you wish to allow use of your version of this file only
 * under the terms of either the GPL or the LGPL, and not to allow others to
 * use your version of this file under the terms of the MPL, indicate your
 * decision by deleting the provisions above and replace them with the notice
 * and other provisions required by the GPL or the LGPL. If you do not delete
 * the provisions above, a recipient may use your version of this file under
 * the terms of any one of the MPL, the GPL or the LGPL.
 *
 * ***** END LICENSE BLOCK ***** */

// glibc < 3.0 (for mkstemp)
#ifndef __USE_MISC
#define __USE_MISC
#endif

#include <algorithm>
#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>
#include <sstream>
#include <string>
#include <utility>
#include <vector>
#include <string.h>
#include <vector>
#include <config.h>
#include "../hunspell/atypes.hxx"
#include "../hunspell/hunspell.hxx"
#include "../hunspell/csutil.hxx"
#include "../hunspell/hunzip.hxx"

#define INPUTLEN 50

#define HUNSPELL_PIPE_HEADING                                                  \
  "@(#) International Ispell Version 3.2.06 (but really Hunspell " VERSION ")" \
                                                                           "\n"
#define HUNSPELL_HEADING "Hunspell "
#define ODF_EXT "odt|ott|odp|otp|odg|otg|ods|ots"
#define ENTITY_APOS "&apos;"
#define UTF8_APOS "\xe2\x80\x99"

// for debugging only
//#define LOG

#ifdef _WIN32
#include <windows.h>

#define LIBDIR "C:\\Hunspell\\"
#define HOME getenv("USERPROFILE")
#define LODIR                                               \
  "C:\\Program Files\\LibreOffice\\share\\extensions;"      \
  "C:\\Program Files (x86)\\LibreOffice\\share\\extensions"
#define DICBASENAME "hunspell_"
#define LOGFILE "C:\\Hunspell\\log"
#define DIRSEPCH '\\'
#define DIRSEP "\\"
#define PATHSEP ";"

#ifdef __MINGW32__
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#endif

#include "../parsers/textparser.hxx"
#include "../parsers/htmlparser.hxx"
#include "../parsers/latexparser.hxx"
#include "../parsers/manparser.hxx"
#include "../parsers/firstparser.hxx"
#include "../parsers/xmlparser.hxx"
#include "../parsers/odfparser.hxx"

#else

// Not Windows
#include <sys/types.h>
#include <sys/stat.h>
#include <dirent.h>
#include <unistd.h>
#include "../parsers/textparser.hxx"
#include "../parsers/htmlparser.hxx"
#include "../parsers/latexparser.hxx"
#include "../parsers/manparser.hxx"
#include "../parsers/firstparser.hxx"
#include "../parsers/xmlparser.hxx"
#include "../parsers/odfparser.hxx"

#define LIBDIR                \
  HUNSPELL_DATADIR "/hunspell:"        \
  HUNSPELL_DATADIR "/myspell:"         \
  HUNSPELL_DATADIR "/myspell/dicts:"   \
  "/usr/share/hunspell:"      \
  "/usr/share/myspell:"       \
  "/usr/share/myspell/dicts"
#define HOME getenv("HOME")
#define LODIR                                       \
  "/opt/libreoffice/share/extensions:"              \
  "/usr/lib/libreoffice/share/extensions:"          \
  "/usr/lib64/libreoffice/share/extensions"
#define DICBASENAME ".hunspell_"
#define LOGFILE "/tmp/hunspell.log"
#define DIRSEPCH '/'
#define DIRSEP "/"
#define PATHSEP ":"
#endif

#ifdef HAVE_ICONV
#include <iconv.h>
#include <errno.h>
char text_conv[MAXLNLEN];
#endif

#ifdef HAVE_LOCALE_H
# include <locale.h>
#endif
#ifdef HAVE_LANGINFO_H
# include <langinfo.h>
#endif
#ifdef ENABLE_NLS
# include <libintl.h>
#else
# undef gettext
# define gettext(Msgid) ((const char *) (Msgid))
# undef textdomain
# define textdomain(Domainname) ((const char *) (Domainname))
#endif

#ifdef HAVE_CURSES_H
#ifdef HAVE_NCURSESW_CURSES_H
#include <ncursesw/curses.h>
#else
#include <curses.h>
#endif
#endif

#ifdef HAVE_READLINE
#include <readline/readline.h>
#else
#define readline scanline
#endif

// file formats:

enum { FMT_TEXT, FMT_LATEX, FMT_HTML, FMT_MAN, FMT_FIRST, FMT_XML, FMT_ODF };

// global variables

std::string wordchars;
char* dicpath = nullptr;
const w_char* wordchars_utf16 = nullptr;
std::vector<w_char> new_wordchars_utf16;
size_t wordchars_utf16_len;
char* dicname = nullptr;
char* privdicname = nullptr;
const char* currentfilename = nullptr;

int modified;  // modified file sign
bool print_filename; // for listing file names in pipe interface

enum {
  NORMAL,
  BADWORD,     // print only bad words
  WORDFILTER,  // print only bad words from 1 word/line input
  BADLINE,     // print only lines with bad words
  STEM,        // stem input words
  ANALYZE,     // analyze input words
  PIPE,        // print only stars for LyX compatibility
  AUTO0,       // search typical error (based on SuggestMgr::suggest())
  AUTO,        // automatic spelling to standard output
  AUTO3,
  GREP,        // print only lines with bad words, with grep-like location info
  GREPONLY,    // print only bad words, with grep-like location info
  GREPSUGGEST, // print bad words and suggestions, with grep-like location info
  SUFFIX,      // print suffixes that can be attached to a given word
  TRACE        // check each word and print nothing of its own
};             // automatic spelling to standard output with gcc error format
int filter_mode = NORMAL;
int printgood = 0;  // print only good words and lines
int printtrace = 0; // report the decisions taken while checking input words
int nodefaultprivdic = 0; // leave out the default personal dictionary
int showpath = 0;   // show detected path of the dictionary
int checkurl = 0;   // check URLs and mail addresses
int checkapos = 0;  // force typographic apostrophe
// typographic apostrophe in the I/O encoding, the ASCII one where that has none
std::string io_apos = UTF8_APOS;
int warn = 0;  // warn potential mistakes (dictionary words with WARN flags)
const char* ui_enc = nullptr;  // locale character encoding (default for I/O)
const char* io_enc = nullptr;  // I/O character encoding

#define DMAX 10  // maximal count of loaded dictionaries

const char* dic_enc[DMAX];  // dictionary encoding
char* path = nullptr;
int dmax = 0;  // dictionary count

bool grep_color = false; // colorize GREP output modes
std::string grep_colors[4] = { // color escape sequences: fn, ln, se, ms
  "35",
  "32",
  "36",
  "1;31",
};

// functions

#ifdef HAVE_ICONV
static const char* fix_encoding_name(const char* enc) {
  if (strcmp(enc, "TIS620-2533") == 0)
    enc = "TIS620";
  return enc;
}
#endif

/* change character encoding */
/* failed, if given, is set instead of printing an error when a character
   has no counterpart in enc2 */
std::string chenc(const std::string& st, const char* enc1, const char* enc2, const char* context = nullptr,
                  bool* failed = nullptr) {
#ifndef HAVE_ICONV
  (void)enc1;
  (void)enc2;
  (void)context;
  (void)failed;
  return st;
#else
  if (st.empty())
    return st;

  if (!enc1 || !enc2 || strcmp(enc1, enc2) == 0)
    return st;

  std::string out(st.size() < 15 ? 15 : st.size(), '\0');
  size_t c1(st.size());
  size_t c2(out.size());
  ICONV_CONST char* source = (ICONV_CONST char*) &st[0];
  char* dest = &out[0];
  iconv_t conv = iconv_open(fix_encoding_name(enc2), fix_encoding_name(enc1));
  if (conv == (iconv_t)-1) {
    if (context)
      fprintf(stderr, "%s: ", context);
    fprintf(stderr, gettext("error - iconv_open: %s -> %s\n"), enc1, enc2);
  } else {
    size_t res;
    while ((res = iconv(conv, &source, &c1, &dest, &c2)) == size_t(-1)) {
      if (errno == E2BIG) {
        //c2 is zero or close to zero
        size_t next_start = out.size() - c2;
        c2 += c1*2;
        out.resize(out.size() + c1*2);
        dest = &out[next_start];
      } else
        break;
    }
    if (res == (size_t)-1) {
      if (failed) {
        *failed = true;
      } else {
        if (context)
          fprintf(stderr, "%s: ", context);
        fprintf(stderr, gettext("error - iconv: %s -> %s\n"), enc1, enc2);
      }
    } else if (res > 0 && failed) {
      // iconv may replace a character that enc2 lacks and count it, instead of failing
      *failed = true;
    }
    iconv_close(conv);
    out.resize(dest - &out[0]);
    return out;
  }

  return st;
#endif
}

TextParser* get_parser(int format, const char* extension, Hunspell* pMS) {
  TextParser* p = nullptr;
  int io_utf8 = 0;
  const char* denc = pMS->get_dict_encoding().c_str();
#ifdef HAVE_ICONV
  if (io_enc) {
    if ((strcmp(io_enc, "UTF-8") == 0) || (strcmp(io_enc, "utf-8") == 0) ||
        (strcmp(io_enc, "UTF8") == 0) || (strcmp(io_enc, "utf8") == 0)) {
      io_utf8 = 1;
      io_enc = "UTF-8";
    }
  } else if (ui_enc) {
    io_enc = ui_enc;
    if (strcmp(ui_enc, "UTF-8") == 0)
      io_utf8 = 1;
  } else {
    io_enc = denc;
    if (strcmp(denc, "UTF-8") == 0)
      io_utf8 = 1;
  }

  const std::vector<w_char>& vec_wordchars_utf16 = pMS->get_wordchars_utf16();
  const std::string& vec_wordchars = pMS->get_wordchars_cpp();
  wordchars_utf16_len = vec_wordchars_utf16.size();
  wordchars_utf16 = wordchars_utf16_len ? vec_wordchars_utf16.data() : nullptr;
  if ((strcmp(denc, "UTF-8") != 0) && !vec_wordchars.empty()) {
    const char* wchars = vec_wordchars.c_str();
    size_t c1 = vec_wordchars.size();
    // keep one byte of text_conv for the terminator
    size_t c2 = sizeof(text_conv) - 1;
    char* dest = text_conv;
    iconv_t conv = iconv_open("UTF-8", fix_encoding_name(denc));
    if (conv == (iconv_t)-1) {
      fprintf(stderr, gettext("error - iconv_open: %s -> UTF-8\n"), denc);
      wordchars_utf16 = nullptr;
      wordchars_utf16_len = 0;
    } else {
      iconv(conv, (ICONV_CONST char**)&wchars, &c1, &dest, &c2);
      iconv_close(conv);
      *dest = '\0';
      u8_u16(new_wordchars_utf16, text_conv);
      std::sort(new_wordchars_utf16.begin(), new_wordchars_utf16.end());
      wordchars_utf16 = new_wordchars_utf16.data();
      wordchars_utf16_len = new_wordchars_utf16.size();
    }
  }

  if (!io_utf8) {
    // 8-bit input encoding
    // detect letters by unicodeisalpha() and WORDCHARS for tokenization
    char letters[MAXLNLEN];
    char* pletters = letters;
    char ch[2];
    char u8[10];
    *pletters = '\0';
    iconv_t conv = iconv_open("UTF-8", fix_encoding_name(io_enc));
    if (conv == (iconv_t)-1) {
      fprintf(stderr, gettext("error - iconv_open: %s -> UTF-8\n"), io_enc);
    } else {
      for (int i = 32; i < 256; i++) {
        size_t c1 = 1;
        size_t c2 = 10;
        char* dest = u8;
        u8[0] = '\0';
        char* ch8bit = ch;
        ch[0] = (char)i;
        ch[1] = '\0';
        size_t res = iconv(conv, (ICONV_CONST char**)&ch8bit, &c1, &dest, &c2);
        if (res != (size_t)-1) {
          std::vector<w_char> w;
          u8_u16(w, std::string(u8, dest));
          // h and l are single bytes, so the combined code fits in 16 bits.
          unsigned short idx = w.empty() ? 0 : static_cast<unsigned short>((w[0].h << 8) + w[0].l);
          if (unicodeisalpha(idx) ||
              std::binary_search(wordchars_utf16, wordchars_utf16 + wordchars_utf16_len, idx)) {
            *pletters = (char)i;
            pletters++;
          }
        }
      }
      iconv_close(conv);
    }
    *pletters = '\0';
    if (*letters)
      wordchars.assign(letters);
  }
#else
  if (strcmp(denc, "UTF-8") == 0) {
    const std::vector<w_char>& vec_wordchars_utf16 = pMS->get_wordchars_utf16();
    wordchars_utf16 = (vec_wordchars_utf16.size() == 0) ? NULL : vec_wordchars_utf16.data();
    wordchars_utf16_len = vec_wordchars_utf16.size();
    io_utf8 = 1;
  } else {
    std::string casechars = get_casechars(denc);
    std::string wchars = pMS->get_wordchars_cpp();
    wordchars = casechars + wchars;
  }
  io_enc = denc;
#endif

#ifdef HAVE_ICONV
  bool unconvertible = false;
  io_apos = chenc(UTF8_APOS, "UTF-8", io_enc, nullptr, &unconvertible);
  if (unconvertible)
    io_apos = "'";
#else
  io_apos = io_utf8 ? UTF8_APOS : "'";
#endif

  if (io_utf8) {
    switch (format) {
      case FMT_LATEX:
        p = new LaTeXParser(wordchars_utf16, wordchars_utf16_len);
        break;
      case FMT_HTML:
        p = new HTMLParser(wordchars_utf16, wordchars_utf16_len);
        break;
      case FMT_MAN:
        p = new ManParser(wordchars_utf16, wordchars_utf16_len);
        break;
      case FMT_XML:
        p = new XMLParser(wordchars_utf16, wordchars_utf16_len);
        break;
      case FMT_ODF:
        p = new ODFParser(wordchars_utf16, wordchars_utf16_len);
        break;
      case FMT_FIRST:
        p = new FirstParser(wordchars.c_str());
    }
  } else {
    switch (format) {
      case FMT_LATEX:
        p = new LaTeXParser(wordchars.c_str());
        break;
      case FMT_HTML:
        p = new HTMLParser(wordchars.c_str());
        break;
      case FMT_MAN:
        p = new ManParser(wordchars.c_str());
        break;
      case FMT_XML:
        p = new XMLParser(wordchars.c_str());
        break;
      case FMT_ODF:
        p = new ODFParser(wordchars.c_str());
        break;
      case FMT_FIRST:
        p = new FirstParser(wordchars.c_str());
    }
  }

  if ((!p) && (extension)) {
    if ((strcmp(extension, "html") == 0) || (strcmp(extension, "htm") == 0) ||
        (strcmp(extension, "xhtml") == 0)) {
      if (io_utf8) {
        p = new HTMLParser(wordchars_utf16, wordchars_utf16_len);
      } else {
        p = new HTMLParser(wordchars.c_str());
      }
    } else if ((strcmp(extension, "xml") == 0)) {
      if (io_utf8) {
        p = new XMLParser(wordchars_utf16, wordchars_utf16_len);
      } else {
        p = new XMLParser(wordchars.c_str());
      }
    } else if (((strlen(extension) == 3) && (strstr(ODF_EXT, extension) != nullptr)) ||
               ((strlen(extension) == 4) && (extension[0] == 'f') && (strstr(ODF_EXT, extension + 1) != nullptr))) {
      if (io_utf8) {
        p = new ODFParser(wordchars_utf16, wordchars_utf16_len);
      } else {
        p = new ODFParser(wordchars.c_str());
      }
    } else if (((extension[0] > '0') && (extension[0] <= '9'))) {
      if (io_utf8) {
        p = new ManParser(wordchars_utf16, wordchars_utf16_len);
      } else {
        p = new ManParser(wordchars.c_str());
      }
    } else if ((strcmp(extension, "tex") == 0)) {
      if (io_utf8) {
        p = new LaTeXParser(wordchars_utf16, wordchars_utf16_len);
      } else {
        p = new LaTeXParser(wordchars.c_str());
      }
    }
  }
  if (!p) {
    if (io_utf8) {
      p = new TextParser(wordchars_utf16, wordchars_utf16_len);
    } else {
      p = new TextParser(wordchars.c_str());
    }
  }
  p->set_url_checking(checkurl);
  if (io_apos != "'")
    p->set_typographic_apostrophe(io_apos);
  return p;
}

#ifdef LOG
void log(const char* message) {
  FILE* f = fopen(LOGFILE, "a");
  if (f) {
    fprintf(f, "%s\n", message);
    fclose(f);
  } else {
    fprintf(stderr, "Logfile...");
  }
}
#endif

// The userdata is the encoding of the dictionary the record came from.
void print_trace(void* userdata, int depth, const char* line) {
  const char* enc = static_cast<const char*>(userdata);
  fprintf(stdout, "%*s%s\n", depth * 2, "", chenc(line, enc, ui_enc).c_str());
}

// enc is the encoding of in_word: io_enc for a word of the input, ui_enc for a word typed in a
// dialog or read from a personal dictionary
int putdic(const std::string& in_word, const char* enc, Hunspell* pMS, const char* context = nullptr) {
  std::string word = chenc(in_word, enc, pMS->get_dict_encoding().c_str(), context);

  // Runtime dictionary APIs apply ICONV to the word and model separately.
  if (word.empty())
    return 0;

  int ret(0);
  size_t w = word.find('/', 1);
  if (w == std::string::npos) {
    if (word[0] == '*')
      ret = pMS->remove(word.substr(1));
    else
      ret = pMS->add(word);
  } else {
    std::string affix = word.substr(w + 1);
    word.resize(w);
    if (!affix.empty() && affix[0] == '/') // word//pattern (back comp.)
        affix.erase(0, 1);
    ret = pMS->add_with_affix(word, affix);  // word/pattern
  }
  return ret;
}

void load_privdic(const char* filename, Hunspell* pMS) {
  std::ifstream dic;
  dic.open(filename, std::ios_base::in);
  if (dic.is_open()) {
    std::string buf;
    int linenum = 0;
    while (std::getline(dic, buf)) {
      ++linenum;
      std::string ctx = std::string(filename) + ":" +
                        std::to_string(linenum) + ": '" + buf + "'";
      putdic(buf, ui_enc, pMS, ctx.c_str());
    }
  }
}

bool exist(const char* filename) {
  std::ifstream f;
  f.open(filename, std::ios_base::in);
  if (f.is_open()) {
    return true;
  }
  return false;
}

int save_privdic(const std::string& filename, const std::string& filename2, std::vector<std::string>& w,
                 const char* enc) {
  FILE* dic = fopen(filename.c_str(), "r");
  if (dic) {
    fclose(dic);
    dic = fopen(filename.c_str(), "a");
  } else {
    dic = fopen(filename2.c_str(), "a");
  }
  if (!dic)
    return 0;
  for (auto& i : w) {
    i = chenc(i, enc, ui_enc);
    fprintf(dic, "%s\n", i.c_str());
  }
  fclose(dic);
  return 1;
}

const char* basename(const char* s, char c) {
  const char* p = s + strlen(s);
  while ((*p != c) && (p != s))
    p--;
  if (*p == c)
    p++;
  return p;
}

// Append w, in the encoding enc, to the personal dictionary, the -p one or else the default one of
// dicname, and clear w. Returns -1 when there is no home folder, 0 when the file cannot be written,
// 1 on success.
// Without -p and with --no-default-personal the words are kept for this session only.
int save_dicwords(std::vector<std::string>& w, const char* enc) {
  if (!privdicname && nodefaultprivdic) {
    w.clear();
    return 1;
  }
  if (!HOME) {
    fprintf(stderr, "%s", gettext("error - missing HOME variable\n"));
    return -1;
  }
  std::string sbuf(HOME);
#ifndef _WIN32
  sbuf.append("/");
#endif
  size_t offset = 0;
  if (!privdicname) {
    sbuf.append(DICBASENAME);
    sbuf.append(basename(dicname, DIRSEPCH));
  } else {
    offset = sbuf.size();
    sbuf.append(privdicname);
  }
  if (!save_privdic(sbuf.substr(offset), sbuf, w, enc))
    return 0;
  w.clear();
  return 1;
}

char* mystrdup(const char* s) {
  char* d = nullptr;
  if (s) {
    size_t sl = strlen(s) + 1;
    d = (char*)malloc(sl);
    if (d)
      memcpy(d, s, sl);
  }
  return d;
}

#ifdef HAVE_CURSES_H
char* scanline(const char* message) {
  char input[INPUTLEN + 1];
  printw("%s", message);
  echo();
  getnstr(input, INPUTLEN);
  noecho();
  return mystrdup(input);
}
#endif

// convert a word of the input to the encoding of a dictionary
static std::string to_dic_enc(const std::string& word, const char* enc, bool* failed = nullptr) {
  std::string buf(word);
  // 8-bit encoded dictionaries need ASCII apostrophes (eg. English
  // dictionaries)
  if (strcmp(enc, "UTF-8") != 0)
    mystrrep(buf, io_apos, "'");
  return chenc(buf, io_enc, enc, nullptr, failed);
}

// check words in the dictionaries (and set first checked dictionary)
bool check(Hunspell** pMS, int* d, const std::string& token, int* info, std::string* root) {
  std::string word(token);
  mystrrep(word, ENTITY_APOS, "'");
  if (checkapos && io_apos != "'" && word.find('\'') != std::string::npos)
    return false;
  int fit = -1;
  int bad_info = 0;
  for (int i = 0; i < dmax; ++i) {
    // a word with a character that the encoding of the dictionary lacks
    // is not in the dictionary
    bool unconvertible = false;
    std::string buf = to_dic_enc(word, dic_enc[*d], &unconvertible);
    if (!unconvertible && fit == -1)
      fit = *d;
    if (!unconvertible &&
        ((pMS[*d]->spell(buf, info, root) &&
          !(warn && (*info & SPELL_WARN))) ||
         // UTF-8 encoded dictionaries with ASCII apostrophes, but without ICONV
         // support,
         // need also ASCII apostrophes (eg. French dictionaries)
         ((strcmp(dic_enc[*d], "UTF-8") == 0) &&
          buf.find(UTF8_APOS) != std::string::npos &&
          pMS[*d]->spell(mystrrep(buf, UTF8_APOS, "'"), info, root) &&
          !(warn && (*info & SPELL_WARN))))) {
      return true;
    }
    if (!unconvertible)
      bad_info |= *info & (SPELL_FORBIDDEN | SPELL_WARN);
    if (++(*d) == dmax)
      *d = 0;
  }
  // suggest from a dictionary that can hold the word
  if (fit != -1)
    *d = fit;
  *info |= bad_info;
  return false;
}

static size_t trailing_dots(const std::string& text) {
  size_t last = text.find_last_not_of('.');
  return last == std::string::npos ? text.size() : text.size() - last - 1;
}

// suggestions for a word, each ending in at least as many dots as the word
static std::vector<std::string> suggest_keeping_dots(Hunspell* pMS, const std::string& word) {
  std::vector<std::string> wlst = pMS->suggest(word);
  size_t dots = trailing_dots(word);
  for (auto& suggestion : wlst) {
    size_t have = trailing_dots(suggestion);
    if (have < dots)
      suggestion.append(dots - have, '.');
  }
  return wlst;
}

// lengths of the apostrophes at one end of a word, the one next to the word is the last
struct edge_apostrophes {
  size_t inner = 0;  // without the last one
  size_t all = 0;
};

// is there an apostrophe at pos, or before pos? 0 if not, or else its length
static size_t apostrophe_at(const std::string& text, size_t pos, bool before, const std::string& apos) {
  if (before) {
    if (pos < apos.size())
      return 0;
    pos -= apos.size();
  }
  return text.compare(pos, apos.size(), apos) == 0 ? apos.size() : 0;
}

static edge_apostrophes find_apostrophes(const std::string& text, bool at_end, const std::string& typographic, bool ascii) {
  // the dots after the apostrophes go with them
  const size_t dots = at_end ? trailing_dots(text) : 0;
  edge_apostrophes found;
  for (size_t len = dots;;) {
    const size_t pos = at_end ? text.size() - len : len;
    size_t next = ascii ? apostrophe_at(text, pos, at_end, "'") : 0;
    if (!next)
      next = apostrophe_at(text, pos, at_end, typographic);
    if (!next)
      return found;
    found.inner = len == dots ? 0 : len;
    found.all = len += next;
  }
}

static edge_apostrophes token_apostrophes(const std::string& token, bool at_end) {
  // --check-apostrophe takes an ASCII one for a mistake
  return find_apostrophes(token, at_end, io_apos, !checkapos || io_apos == "'");
}

static std::string trimmed(const std::string& token, size_t lead, size_t trail) {
  return token.substr(lead, token.size() - lead - trail);
}

// the dictionary has the word with its apostrophes, but it is not a good one
static bool bad_with_apostrophes(int info) {
  return (info & (SPELL_FORBIDDEN | SPELL_WARN)) != 0;
}

// Check a token of the parser. An apostrophe at its start or end can be a quotation mark, as in
// 'word', so if the word is not good with it, leave it out of the token and check the rest.
static bool check_token(TextParser* parser, Hunspell** pMS, int* d, std::string& token, int* info, std::string* root) {
  *info = 0;
  if (check(pMS, d, parser->get_word(token), info, root))
    return true;
  const edge_apostrophes lead = token_apostrophes(token, false);
  const edge_apostrophes trail = token_apostrophes(token, true);
  if ((!lead.all && !trail.all) || bad_with_apostrophes(*info))
    return false;
  // only quotation marks
  if (lead.all + trail.all >= token.size())
    return true;

  std::vector<size_t> leads(1, 0), trails(1, 0);
  for (size_t i : {lead.inner, lead.all})
    if (i)
      leads.push_back(i);
  for (size_t i : {trail.inner, trail.all})
    if (i)
      trails.push_back(i);
  for (size_t l : leads) {
    for (size_t t : trails) {
      if (!l && !t)
        continue;
      int trimmed_info = 0;
      const std::string word = trimmed(token, l, t);
      if (check(pMS, d, parser->get_word(word), &trimmed_info, root)) {
        *info = trimmed_info;
        token = word;
        return true;
      }
    }
  }
  return false;
}

// leave the quotation marks out of a misspelled token
static void trim_token(TextParser* parser, std::string& token, size_t lead, size_t trail) {
  if (lead + trail < token.size() &&
      parser->trim_token(token.substr(0, lead), token.substr(token.size() - trail)))
    token = trimmed(token, lead, trail);
}

// suggestions for a misspelled token, without its quotation marks
static std::vector<std::string> suggest_token(TextParser* parser, Hunspell* pMS, const char* enc, std::string& token, int info) {
  const auto suggest = [&]() {
    std::string word = to_dic_enc(parser->get_word(token), enc);
    return suggest_keeping_dots(pMS, mystrrep(word, ENTITY_APOS, "'"));
  };
  std::vector<std::string> wlst = suggest();
  const edge_apostrophes lead = token_apostrophes(token, false);
  const edge_apostrophes trail = token_apostrophes(token, true);
  if ((!lead.all && !trail.all) || bad_with_apostrophes(info))
    return wlst;
  // the word can need its apostrophe: 's-Gravenhge -> 's-Gravenhage
  const auto needed = [&](bool at_end) {
    return !wlst.empty() && find_apostrophes(wlst[0], at_end, UTF8_APOS, true).all;
  };
  const size_t whole = token.size();
  trim_token(parser, token, needed(false) ? lead.inner : lead.all, needed(true) ? trail.inner : trail.all);
  return token.size() == whole ? wlst : suggest();
}

static bool is_zipped_odf(TextParser* parser, const char* extension) {
  // ODFParser and not flat ODF
  return dynamic_cast<ODFParser*>(parser) && (extension && extension[0] != 'f');
}

static bool secure_filename(const char* filename) {
  for (const char* p = filename; *p; ++p) {
    if (!((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') ||
          (*p >= '0' && *p <= '9') || *p == '.' || *p == '-' ||
          *p == '_' || *p == '/' || *p == ' ' || *p == '~'))
      return false;
  }
  return true;
}

// a name that starts with '-' gets a "./" in front, so that it reads as a file name, not an option
static std::string file_operand(const char* filename) {
  if (filename[0] == '-')
    return std::string("./") + filename;
  return filename;
}

char* mymkdtemp(char *templ) {
#ifdef _WIN32
  (void)templ;
  char *odftmpdir = tmpnam(NULL);
  if (!odftmpdir) {
    return NULL;
  }
  if (system((std::string("mkdir \"") + odftmpdir + "\"").c_str()) != 0) {
    return NULL;
  }
  return odftmpdir;
#else
  return mkdtemp(templ);
#endif
}

// read a whole line, however long, without its newline
static bool read_line(FILE* f, std::string& line) {
  line.clear();
  int c;
  while ((c = getc(f)) != EOF) {
    if (c == '\n')
      return true;
    line.push_back((char)c);
  }
  return !line.empty();
}

// print a line with its NUL bytes, followed by a newline
static void print_line(const std::string& line) {
  fwrite(line.data(), 1, line.size(), stdout);
  fputc('\n', stdout);
}

bool is_octal(char c) {
  return (c >= '0' && c <= '7');
}

void report_bad_color(char const* start, char const* end) {
  fprintf(stderr, gettext("error - invalid color specifier, '%.*s'\n"),
          static_cast<int>(end - start), start);
}

void read_color(char const* start, char const* end) {
  if ((end - start) < 4) {
    report_bad_color(start, end);
    return;
  }

  int which = -1;
  if (strncmp(start, "fn=", 3) == 0)
    which = 0;
  else if (strncmp(start, "ln=", 3) == 0)
    which = 1;
  else if (strncmp(start, "se=", 3) == 0)
    which = 2;
  else if (strncmp(start, "ms=", 3) == 0)
    which = 3;

  char const* c = start + 3;
  bool okay = (which >= 0);
  while (c < end && okay) {
    if (c[1] == ';' || (c + 1) >= end) {
      if (!is_octal(c[0]))
        okay = false;
      else
        c += 2;
    } else if (c[2] != ';' && (c + 2) < end) {
      okay = false;
    } else if (c[0] != '0' && c[0] != '3' && c[0] != '4') {
      okay = false;
    } else if (!is_octal(c[1])) {
      okay = false;
    } else {
      c += 3;
    }
  }

  if (okay)
    grep_colors[which] = std::string(start + 3, end);
  else
    report_bad_color(start, end);
}

bool read_colors(char const* envname) {
  char const* colors = getenv(envname);
  if (!colors || !*colors)
    return false;

  while (char const* delim = strchr(colors, ':')) {
    read_color(colors, delim);
    colors = delim + 1;
  }
  if (*colors)
    read_color(colors, colors + strlen(colors));

  return true;
}

void cprintf(int color, char const* format, ...) {
  if (grep_color)
    fprintf(stdout, "\e[%sm", grep_colors[color].c_str());
  va_list args;
  va_start(args, format);
  vfprintf(stdout, format, args);
  va_end(args);
  if (grep_color)
    fprintf(stdout, "\e[0m");
}

void print_grep_pre(char const* filename, int lineno) {
  if (filename) {
    cprintf(0, "%s", filename);
    cprintf(2, ":");
  }
  cprintf(1, "%d", lineno);
  cprintf(2, ": ");
}

void print_grep(char const* filename, int lineno, std::string const& token,
                char const* suggestion = nullptr) {
  print_grep_pre(filename, lineno);
  cprintf(3, "%s", token.c_str());
  if (suggestion)
    fprintf(stdout, " -> %s\n", suggestion);
  else
    fprintf(stdout, "\n");
}

void print_grep(char const* filename, int lineno, char const* buffer,
                std::vector<std::pair<int, int>> spans = {}) {
  print_grep_pre(filename, lineno);
  int last = 0;
  for (auto const& s : spans) {
    if (s.first > 0)
      fprintf(stdout, "%.*s", s.first - last, buffer + last);
    cprintf(3, "%.*s", s.second, buffer + s.first);
    last = s.first + s.second;
  }
  fprintf(stdout, "%s\n", buffer + last);
}

void pipe_interface(Hunspell** pMS, int format, FILE* fileid, char* filename) {
  std::string line;
  std::vector<std::string> dicwords;
  int pos;
  int bad;
  int lineno = 0;
  int terse_mode = 0;
  int verbose_mode = 0;
  int d = 0;
  char* odftmpdir = nullptr;
  std::vector<std::pair<int, int>> bad_words;

  bool io_is_utf8 = io_enc && strcmp(io_enc, "UTF-8") == 0;

  std::string filename_prefix = (print_filename) ? currentfilename + std::string(": ") : "";
  char const* maybe_filename = (print_filename ? currentfilename : nullptr);

  const char* extension = (filename) ? basename(filename, '.') : nullptr;
  TextParser* parser = get_parser(format, extension, pMS[0]);
  char tmpdirtemplate[] = "/tmp/hunspellXXXXXX";

  bool bZippedOdf = is_zipped_odf(parser, extension);
  // access content.xml of ODF
  if (bZippedOdf) {
    odftmpdir = mymkdtemp(tmpdirtemplate);
    if (!odftmpdir) {
      perror(gettext("Can't create tmp dir"));
      exit(1);
    }
    if (!secure_filename(filename)) {
      fprintf(stderr, gettext("Can't open %s.\n"), filename);
      if (system((std::string("rmdir \"") + odftmpdir + "\"").c_str()) != 0) {
        perror("temp dir delete failed");
      }
      exit(1);
    }
    // break 1-line XML of zipped ODT documents at </style:style> and </text:p>
    // to avoid tokenization problems (fgets could stop within an XML tag)
    std::ostringstream sbuf;
    sbuf << "unzip -p \"" << file_operand(filename) << "\" content.xml | sed "
            "\"s/\\(<\\/text:p>\\|<\\/style:style>\\)\\(.\\)/\\1\\n\\2/g;s/<\\/\\?text:span[^>]*>//g\" "
            ">" << odftmpdir << "/content.xml";
    if (system(sbuf.str().c_str()) != 0) {
      perror(gettext("Can't open inputfile"));
      if (system((std::string("rmdir \"") + odftmpdir + "\"").c_str()) != 0) {
        perror("temp dir delete failed");
      }
      exit(1);
    }
    std::string file(odftmpdir);
    file.append("/content.xml");
    fileid = fopen(file.c_str(), "r");
    if (fileid == nullptr) {
      perror(gettext("Can't open inputfile"));
      if (system((std::string("rmdir \"") + odftmpdir + "\"").c_str()) != 0) {
        perror("temp dir delete failed");
      }
      exit(1);
    }
  }

  if (filter_mode == NORMAL) {
    fprintf(stdout, "%s", gettext(HUNSPELL_HEADING));
    fprintf(stdout, "%s", VERSION);
    const std::string& version = pMS[0]->get_version_cpp();
    if (!version.empty())
      fprintf(stdout, " - %s", version.c_str());
    fprintf(stdout, "\n");
    fflush(stdout);
  }

nextline:
  while (read_line(fileid, line)) {
    const char* buf = line.c_str();
    lineno++;
#ifdef LOG
    log(buf);
#endif
    bad = 0;
    pos = 0;
    bad_words.clear();

    // execute commands
    if (filter_mode == PIPE) {
      pos = -1;
      switch (buf[0]) {
        case '%': {
          verbose_mode = terse_mode = 0;
          break;
        }
        case '!': {
          terse_mode = 1;
          break;
        }
        case '`': {
          verbose_mode = 1;
          break;
        }
        case '+': {
          delete parser;
          parser = get_parser(FMT_LATEX, nullptr, pMS[0]);
          parser->set_url_checking(checkurl);
          break;
        }
        case '-': {
          delete parser;
          parser = get_parser(format, nullptr, pMS[0]);
          break;
        }
        case '@': {
          putdic(buf + 1, io_enc, pMS[d]);
          break;
        }
        case '*': {
          std::string word(buf + 1);
          dicwords.push_back(word);
          putdic(word, io_enc, pMS[d]);
          break;
        }
        case '#': {
          if (save_dicwords(dicwords, io_enc) < 0)
            continue;
          break;
        }
        case '^': {
          pos = 1;
          break;
        }
        case '~': {
          // The ispell line that sets the string character type from a
          // filename is accepted and ignored, so it is not checked as a word.
          break;
        }

        default: {
          pos = 0;
          break;
        }

      }  // end switch
    }    // end filter_mode == PIPE

    if (pos >= 0) {
      parser->put_line(line.substr(pos));
      size_t prev_byte_offset = 0;
      size_t prev_char_offset = 0;
      std::string token;
      while (parser->next_token(token)) {
        token = parser->get_word(token);
        mystrrep(token, ENTITY_APOS, "'");
        switch (filter_mode) {
          case GREPONLY:
          case BADWORD: {
            int info;
            if (!check_token(parser, pMS, &d, token, &info, nullptr)) {
              bad = 1;
              if (!bad_with_apostrophes(info))
                trim_token(parser, token, token_apostrophes(token, false).all, token_apostrophes(token, true).all);
              if (!printgood) {
                if (filter_mode == GREPONLY) {
                  print_grep(maybe_filename, lineno, token);
                } else {
                  fprintf(stdout, "%s%s\n", filename_prefix.c_str(), token.c_str());
                }
              }
            } else if (printgood) {
              if (filter_mode == GREPONLY) {
                print_grep(maybe_filename, lineno, token);
              } else {
                fprintf(stdout, "%s%s\n", filename_prefix.c_str(), token.c_str());
              }
            }
            continue;
          }

          case WORDFILTER: {
            int info;
            if (!check_token(parser, pMS, &d, token, &info, nullptr)) {
              if (!printgood)
                print_line(line);
            } else {
              if (printgood)
                print_line(line);
            }
            goto nextline;
          }

          case GREP:
          case BADLINE: {
            int info;
            if (!check_token(parser, pMS, &d, token, &info, nullptr)) {
              bad = 1;

              int start = parser->get_tokenpos() + pos;
              int len = static_cast<int>(token.size());
              bad_words.emplace_back(start, len);
            }
            continue;
          }

          case AUTO0:
          case AUTO:
          case AUTO3:
          case GREPSUGGEST: {
            FILE* f = (filter_mode == AUTO) ? stderr : stdout;
            int info;
            if (!check_token(parser, pMS, &d, token, &info, nullptr)) {
              bad = 1;
              std::vector<std::string> wlst =
                  suggest_token(parser, pMS[d], dic_enc[d], token, info);
              if (!wlst.empty()) {
                std::string best_io = chenc(wlst[0], dic_enc[d], io_enc);
                std::string orig_token(token);
                parser->change_token(best_io.c_str());
                parser->skip_replacement();
                if (filter_mode == GREPSUGGEST) {
                  print_grep(maybe_filename, lineno,
                             chenc(orig_token, io_enc, ui_enc),
                             chenc(wlst[0], dic_enc[d], ui_enc).c_str());
                } else if (filter_mode == AUTO3) {
                  fprintf(f, "%s:%d: Locate: %s | Try: %s\n", currentfilename,
                          lineno, chenc(orig_token, io_enc, ui_enc).c_str(),
                          chenc(wlst[0], dic_enc[d], ui_enc).c_str());
                } else {
                  fprintf(f, gettext("Line %d: %s -> "), lineno,
                          chenc(orig_token, io_enc, ui_enc).c_str());
                  fprintf(f, "%s\n", chenc(wlst[0], dic_enc[d], ui_enc).c_str());
                }
              } else {
                if (filter_mode == GREPSUGGEST) {
                  print_grep(maybe_filename, lineno,
                             chenc(token, io_enc, ui_enc));
                } else if (filter_mode == AUTO3) {
                  fprintf(f, "%s:%d: Locate: %s\n", currentfilename, lineno,
                          chenc(token, io_enc, ui_enc).c_str());
                }
              }
            }
            continue;
          }

          case STEM: {
            std::vector<std::string> result =
              pMS[d]->stem(to_dic_enc(token, dic_enc[d]));
            if (result.empty() && !token.empty() && token[token.size() - 1] == '.') {
              token.resize(token.size() - 1);
              result = pMS[d]->stem(to_dic_enc(token, dic_enc[d]));
            }
            std::string token_ui = chenc(token, io_enc, ui_enc);
            for (const auto& i : result) {
              fprintf(stdout, "%s %s\n", token_ui.c_str(), chenc(i, dic_enc[d], ui_enc).c_str());
            }
            if (result.empty())
              fprintf(stdout, "%s\n", token_ui.c_str());
            fprintf(stdout, "\n");
            continue;
          }

          case SUFFIX: {
            std::vector<std::string> wlst = pMS[d]->suffix_suggest(to_dic_enc(token, dic_enc[d]));
            for (const auto& j : wlst) {
              fprintf(stdout, "Suffix Suggestions are %s \n", chenc(j, dic_enc[d], ui_enc).c_str());
            }
            fflush(stdout);
            continue;
          }
          case ANALYZE: {
            std::vector<std::string> result =
              pMS[d]->analyze(to_dic_enc(token, dic_enc[d]));
            if (result.empty() && !token.empty() && token[token.size() - 1] == '.') {
              token.resize(token.size() - 1);
              result = pMS[d]->analyze(to_dic_enc(token, dic_enc[d]));
            }
            std::string token_ui = chenc(token, io_enc, ui_enc);
            for (const auto& i : result) {
              fprintf(stdout, "%s %s\n", token_ui.c_str(), chenc(i, dic_enc[d], ui_enc).c_str());
            }
            if (result.empty())
              fprintf(stdout, "%s\n", token_ui.c_str());
            fprintf(stdout, "\n");
            continue;
          }

          case TRACE: {
            pMS[d]->spell(to_dic_enc(token, dic_enc[d]));
            fflush(stdout);
            continue;
          }

          case PIPE: {
            int info;
            std::string root;
            if (check_token(parser, pMS, &d, token, &info, &root)) {
              if (!terse_mode) {
                if (verbose_mode)
                  fprintf(stdout, "* %s\n", token.c_str());
                else
                  fprintf(stdout, "*\n");
              }
              fflush(stdout);
            } else {
              std::vector<std::string> wlst = suggest_token(parser, pMS[d], dic_enc[d], token, info);
              size_t byte_offset = parser->get_tokenpos() + pos;
              size_t char_offset = prev_char_offset;
              if (io_is_utf8) {
                for (size_t i = prev_byte_offset; i < byte_offset; i++) {
                  if ((buf[i] & 0xc0) != 0x80)
                    char_offset++;
                }
              } else {
                char_offset = byte_offset;
              }
              prev_byte_offset = byte_offset;
              prev_char_offset = char_offset;
              for (auto& j : wlst) {
                j = chenc(j, dic_enc[d], io_enc);
              }
              if (wlst.empty()) {
                fprintf(stdout, "# %s %zu", token.c_str(), char_offset);
              } else {
                fprintf(stdout, "& %s %u %zu: ", token.c_str(), static_cast<unsigned int>(wlst.size()), char_offset);
                fprintf(stdout, "%s", wlst[0].c_str());
              }
              for (size_t j = 1; j < wlst.size(); ++j) {
                  fprintf(stdout, ", %s", wlst[j].c_str());
              }
              fprintf(stdout, "\n");
              fflush(stdout);
            }
            continue;
          }

          case NORMAL: {
            int info;
            std::string root;
            if (check_token(parser, pMS, &d, token, &info, &root)) {
              if (info & SPELL_COMPOUND) {
                fprintf(stdout, "-\n");
              } else if (!root.empty()) {
                fprintf(stdout, "+ %s\n", chenc(root, dic_enc[d], ui_enc).c_str());
              } else {
                fprintf(stdout, "*\n");
              }
              fflush(stdout);
            } else {
              std::vector<std::string> wlst = suggest_token(parser, pMS[d], dic_enc[d], token, info);
              size_t byte_offset = parser->get_tokenpos() + pos;
              size_t char_offset = prev_char_offset;
              if (io_is_utf8) {
                for (size_t i = prev_byte_offset; i < byte_offset; i++) {
                  if ((buf[i] & 0xc0) != 0x80)
                    char_offset++;
                }
              } else {
                char_offset = byte_offset;
              }
              prev_byte_offset = byte_offset;
              prev_char_offset = char_offset;
              for (auto& j : wlst) {
                j = chenc(j, dic_enc[d], ui_enc);
              }
              std::string token_ui = chenc(token, io_enc, ui_enc);
              if (wlst.empty()) {
                fprintf(stdout, "# %s %zu", token_ui.c_str(),
                        char_offset);
              } else {
                fprintf(stdout, "& %s %u %zu: ", token_ui.c_str(),
                        static_cast<unsigned int>(wlst.size()), char_offset);
                fprintf(stdout, "%s", wlst[0].c_str());
              }
              for (size_t j = 1; j < wlst.size(); ++j) {
                fprintf(stdout, ", %s", wlst[j].c_str());
              }
              fprintf(stdout, "\n");
              fflush(stdout);
            }
          }
        }
      }

      switch (filter_mode) {
        case AUTO: {
          print_line(parser->get_line());
          break;
        }

        case BADLINE: {
          if (((printgood) && (!bad)) || (!printgood && (bad)))
            print_line(line);
          break;
        }

        case GREP: {
          if (!printgood && bad) {
            print_grep(maybe_filename, lineno, buf, bad_words);
          }
          else if (printgood && !bad) {
            print_grep(maybe_filename, lineno, buf);
          }
          break;
        }

        case PIPE:
        case NORMAL: {
          fprintf(stdout, "\n");
          fflush(stdout);
          break;
        }
      }
    }  // if
  }    // while

  if (bZippedOdf) {
    fclose(fileid);
    std::ostringstream sbuf;
    sbuf << odftmpdir << "/content.xml";
    if (remove(sbuf.str().c_str()) != 0) {
      perror("temp file delete failed");
    }
    sbuf.str("");
    sbuf << "rmdir \"" << odftmpdir << "\"";
    if (system(sbuf.str().c_str()) != 0) {
      perror("temp dir delete failed");
    }
  }

  delete parser;
}  // pipe_interface

#ifdef HAVE_READLINE

#ifdef HAVE_CURSES_H
static std::string rltext;

// set base text of input line
static int set_rltext() {
  if (!rltext.empty()) {
    rl_insert_text(rltext.c_str());
    rltext.clear();
    rl_startup_hook = (rl_hook_func_t*)nullptr;
  }
  return 0;
}

#endif

// Readline escape
static int rl_escape(int /*count*/, int /*key*/) {
  rl_delete_text(0, rl_end);
  rl_done = 1;
  return 0;
}
#endif

#ifdef HAVE_CURSES_H
int expand_tab(std::string& dest, const std::string& in_src) {
  dest.clear();
  dest.reserve(in_src.size());
  const char *src = in_src.c_str();
  int u8 = ((ui_enc != nullptr) && (strcmp(ui_enc, "UTF-8") == 0)) ? 1 : 0;
  int chpos = 0;
  for (int j = 0; (src[j] != '\0') && (src[j] != '\r'); j++) {
    if (src[j] == '\t') {
      int end = 8 - (chpos % 8);
      for (int k = 0; k < end; k++) {
        dest.push_back(' ');
        chpos++;
      }
    } else {
      dest.push_back(src[j]);
      if (!u8 || (src[j] & 0xc0) != 0x80)
        chpos++;
    }
  }
  return chpos;
}

// UTF-8-aware version of strncpy (but output is always null terminated)
// What we should deal in is cursor position cells in a terminal emulator,
// i.e. the number of visual columns occupied like wcwidth/wcswidth does
// What we're really current doing is to deal in the number of characters,
// like mbstowcs which isn't quite correct, but close enough for western
// text in UTF-8
void strncpyu8(std::string& dest, const std::string& in_src, int begin, int n) {
  dest.clear();
  const char *src = in_src.c_str();
  if (n) {
    int u8 = ((ui_enc != nullptr) && (strcmp(ui_enc, "UTF-8") == 0)) ? 1 : 0;
    for (int i = 0; i < begin + n;) {
      if (!*src)
        break;  // source is at it's end
      if (!u8 || (*src & 0xc0) != 0x80)
        i++;            // new character
      if (i > begin) {  // copy char (w/ utf-8 bytes)
        dest.push_back(*src++);
        while (u8 && (*src & 0xc0) == 0x80)
          dest.push_back(*src++);
      } else {  // skip char (w/ utf-8 bytes)
        ++src;
        while (u8 && (*src & 0xc0) == 0x80)
          ++src;
      }
    }
  }
}

// See strncpyu8 for gotchas
int strlenu8(const std::string& in_src) {
  const char *src = in_src.c_str();
  int u8 = ((ui_enc != nullptr) && (strcmp(ui_enc, "UTF-8") == 0)) ? 1 : 0;
  int i = 0;
  while (*src) {
    if (!u8 || (*src & 0xc0) != 0x80)
      i++;
    ++src;
  }
  return i;
}

void dialogscreen(TextParser* parser,
                  std::string& token,
                  char* filename,
                  int forbidden,
                  std::vector<std::string>& wlst) {
  int x, y;
  getmaxyx(stdscr, y, x);
  clear();

  if (forbidden & SPELL_FORBIDDEN)
    printw(gettext("FORBIDDEN!"));
  else if (forbidden & SPELL_WARN)
    printw(gettext("Spelling mistake?"));

  printw(gettext("\t%s\t\tFile: %s\n\n"), chenc(token, io_enc, ui_enc).c_str(),
         filename);

  // handle long lines and tabulators
  std::string lines[MAXPREVLINE];
  std::string prevLine;
  for (int i = 0; i < MAXPREVLINE; i++) {
    prevLine = parser->get_prevline(i);
    expand_tab(lines[i], chenc(prevLine, io_enc, ui_enc));
  }

  prevLine = parser->get_prevline(0);
  std::string line = prevLine.substr(0, parser->get_tokenpos());
  std::string line2;
  int tokenbeg = expand_tab(line2, chenc(line, io_enc, ui_enc));

  prevLine = parser->get_prevline(0);
  line = prevLine.substr(0, parser->get_tokenpos() + token.size());
  int tokenend = expand_tab(line2, chenc(line, io_enc, ui_enc));

  int rowindex = (tokenend - 1) / x;
  int beginrow = rowindex - tokenbeg / x;
  if (beginrow >= MAXPREVLINE)
    beginrow = MAXPREVLINE - 1;

  int ri = rowindex;
  int prevline = 0;

  for (int i = 0; i < MAXPREVLINE; i++) {
    strncpyu8(line, lines[prevline], x * rowindex, x);
    mvprintw(MAXPREVLINE + 1 - i, 0, "%s", line.c_str());
    const bool finished = i == MAXPREVLINE - 1;
    if (!finished) {
      rowindex--;
      if (rowindex == -1) {
        prevline++;
        rowindex = strlenu8(lines[prevline]) / x;
      }
    }
  }

  strncpyu8(line, lines[0], x * (ri - beginrow), tokenbeg % x);
  mvprintw(MAXPREVLINE + 1 - beginrow, 0, "%s", line.c_str());
  attron(A_REVERSE);
  printw("%s", chenc(token, io_enc, ui_enc).c_str());
  attroff(A_REVERSE);

  mvprintw(MAXPREVLINE + 2, 0, "\n");
  for (size_t i = 0; i < wlst.size(); ++i) {
    if ((wlst.size() > 10) && (i < 10)) {
      printw(" 0%zu: %s\n", i, chenc(wlst[i], io_enc, ui_enc).c_str());
    } else {
      printw(" %zu: %s\n", i, chenc(wlst[i], io_enc, ui_enc).c_str());
    }
  }

  /* TRANSLATORS: the capital letters are shortcuts, mark one letter similarly
     in your translation and translate the standalone letter accordingly later
     */
  mvprintw(y - 3, 0, "%s\n", gettext("\n[SPACE] R)epl A)ccept I)nsert U)ncap "
                                     "S)tem Q)uit e(X)it or ? for help\n"));
}

std::string lower_first_char(const std::string& token, const char* ioenc, int langnum) {
  std::string utf8str = chenc(token, ioenc, "UTF-8");
  std::vector<w_char> u;
  u8_u16(u, utf8str);
  if (!u.empty())
    u[0] = lower_utf(u[0], langnum);
  std::string scratch;
  u16_u8(scratch, u);
  return chenc(scratch, "UTF-8", ioenc);
}

static bool keymatch(int c, const char* key) {
  int k = (unsigned char)key[0];
  if (k >= 'a' && k <= 'z')
    return c == k || c == k - ('a' - 'A');
  if (k >= 'A' && k <= 'Z')
    return c == k || c == k + ('a' - 'A');
  return c == k;
}

// for terminal interface
int dialog(TextParser* parser,
           Hunspell* pMS,
           std::string& token,
           char* filename,
           std::vector<std::string>& wlst,
           int forbidden) {
  std::vector<std::string> dicwords;
  int c;

  dialogscreen(parser, token, filename, forbidden, wlst);

  char firstletter = '\0';

  while ((c = getch())) {
    if ((firstletter != '\0') && ((c < '0') || (c > '9'))) {
      firstletter = '\0';
      dialogscreen(parser, token, filename, forbidden, wlst);
      if (c == 27 || c == 127 || c == 8 || c == KEY_BACKSPACE)
        continue;
    }
    switch (c) {
      case '0':
      case '1':
        if ((firstletter == '\0') && (wlst.size() > 10)) {
          firstletter = c;
          printw("%c", c);
          break;
        }
      // fallthrough
      case '2':
      case '3':
      case '4':
      case '5':
      case '6':
      case '7':
      case '8':
      case '9':
        modified = 1;
        if (firstletter == '1') {
          c += 10;
        }
        firstletter = '\0';
        c -= '0';
        if (c >= static_cast<int>(wlst.size())) {
          dialogscreen(parser, token, filename, forbidden, wlst);
          break;
        }
        if (checkapos) {
          std::string sbuf(wlst[c]);
          mystrrep(sbuf, "'", io_apos);
          parser->change_token(sbuf.c_str());
        } else {
          parser->change_token(wlst[c].c_str());
        }
        return 0;
      case ' ':
        return 0;
      case '?':
        clear();
        printw(gettext(
            "Whenever a word is found that is not in the dictionary\n"
            "it is printed on the first line of the screen.  If the "
            "dictionary\n"
            "contains any similar words, they are listed with a number\n"
            "next to each one.  You have the option of replacing the word\n"
            "completely, or choosing one of the suggested words.\n"));
        printw(gettext("\nCommands are:\n\n"));
        printw(gettext("R	Replace the misspelled word completely.\n"));
        printw(gettext("Space	Accept the word this time only.\n"));
        printw(
            gettext("A	Accept the word for the rest of this session.\n"));
        printw(gettext(
            "I	Accept the word, and put it in your private dictionary.\n"));
        printw(gettext(
            "U	Accept and add lowercase version to private dictionary.\n"));
        printw(
            gettext("S\tAsk a stem and a model word and store them in the "
                    "private dictionary.\n"
                    "\tThe stem will be accepted also with the affixes of the "
                    "model word.\n"));
        printw(gettext("0-n	Replace with one of the suggested words.\n"));
        printw(gettext(
            "X	Write the rest of this file, ignoring misspellings, and start "
            "next file.\n"));
        printw(
            gettext("Q	Quit immediately. Asks for confirmation. Leaves file "
                    "unchanged.\n"));
        printw(gettext("^Z	Suspend program. Restart with fg command.\n"));
        printw(gettext("?	Show this help screen.\n"));
        printw(gettext("\n-- Type space to continue -- \n"));
        while (getch() != ' ')
          ;
      // fall-through
      case 12: {
        dialogscreen(parser, token, filename, forbidden, wlst);
        break;
      }
      default: {
        /* TRANSLATORS: translate this letter according to the shortcut letter
           used
           previously in the  translation of "R)epl" before */
        if (keymatch(c, gettext("r"))) {
          modified = 1;

#ifdef HAVE_READLINE
          endwin();
          rltext.clear();
          if (!rltext.empty())
            rl_startup_hook = set_rltext;
#endif
          char* temp = readline(gettext("Replace with: "));
#ifdef HAVE_READLINE
          initscr();
          cbreak();
#endif

          if ((!temp) || (temp[0] == '\0')) {
            free(temp);
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          }

          bool unconvertible = false;
          std::string i = chenc(temp, ui_enc, io_enc, nullptr, &unconvertible);
          free(temp);
          if (unconvertible) {
            dialogscreen(parser, token, filename, forbidden, wlst);
            printw(gettext(
                "This word cannot be converted to the encoding of the file. "
                "Press any key!"));
            getch();
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          }
          if (checkapos) {
            mystrrep(i, "'", io_apos);
          }
          parser->change_token(i.c_str());

          return 2;  // replace
        }
        /* TRANSLATORS: translate these letters according to the shortcut letter
           used
           previously in the  translation of "U)ncap" and I)nsert before */
        bool u_match = keymatch(c, gettext("u"));
        bool i_match = keymatch(c, gettext("i"));

        if (u_match || i_match) {
          std::string word = i_match
                      ? token
                      : lower_first_char(token, io_enc, pMS->get_langnum());
          dicwords.push_back(chenc(word, io_enc, ui_enc));
          // save
          int saved = save_dicwords(dicwords, ui_enc);
          if (saved < 0)
            break;
          if (saved == 0) {
            fprintf(stderr, gettext("Cannot update personal dictionary."));
            break;
          }
        }  // no break
        /* TRANSLATORS: translate this letter according to the shortcut letter
           used
           previously in the  translation of "U)ncap" and I)nsert before */
        if (u_match || i_match || keymatch(c, gettext("a"))) {
          modified = 1;
          putdic(token, io_enc, pMS);
          return 0;
        }
        /* TRANSLATORS: translate this letter according to the shortcut letter
           used
           previously in the  translation of "S)tem" before */
        if (keymatch(c, gettext("s"))) {
          modified = 1;

          std::string w(token);
          size_t n_last_of = w.find_last_of('-');
          if (n_last_of != std::string::npos) {
            w.resize(n_last_of);
          }

#ifdef HAVE_READLINE
          endwin();
          rltext = chenc(w, io_enc, ui_enc);
          if (!rltext.empty())
            rl_startup_hook = set_rltext;
#endif
          char* temp = readline(gettext("New word (stem): "));

          if ((!temp) || (temp[0] == '\0')) {
            free(temp);
#ifdef HAVE_READLINE
            initscr();
            cbreak();
#endif
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          }

          w.assign(temp);
          free(temp);

#ifdef HAVE_READLINE
          initscr();
          cbreak();
#endif
          dialogscreen(parser, token, filename, forbidden, wlst);
          refresh();

#ifdef HAVE_READLINE
          endwin();
          rltext.clear();
          if (!rltext.empty())
            rl_startup_hook = set_rltext;
#endif
          temp = readline(gettext("Model word (a similar dictionary word): "));

#ifdef HAVE_READLINE
          initscr();
          cbreak();
#endif

          if ((!temp) || (temp[0] == '\0')) {
            free(temp);
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          }

          std::string w2(temp);
          free(temp);

          std::string w3;
          w3.append(w);
          w3.append("/");
          w3.append(w2);

          if (!putdic(w3, ui_enc, pMS)) {
            dicwords.push_back(w3);

            w3.clear();
            w3.append(w);
            w3.append("-/");
            w3.append(w2);
            w3.append("-");
            if (!putdic(w3, ui_enc, pMS)) {
              dicwords.push_back(std::move(w3));
            }
            // save
            int saved = save_dicwords(dicwords, ui_enc);
            if (saved < 0)
              continue;
            if (saved == 0) {
              fprintf(stderr, gettext("Cannot update personal dictionary."));
              break;
            }

          } else {
            dialogscreen(parser, token, filename, forbidden, wlst);
            printw(gettext(
                "Model word must be in the dictionary. Press any key!"));
            getch();
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          }
          return 0;
        }
        /* TRANSLATORS: translate this letter according to the shortcut letter
           used
           previously in the  translation of "e(X)it" before */
        if (keymatch(c, gettext("x"))) {
          return 1;
        }
        /* TRANSLATORS: translate this letter according to the shortcut letter
           used
           previously in the  translation of "Q)uit" before */
        if (keymatch(c, gettext("q"))) {
          if (modified) {
            printw(
                gettext("Are you sure you want to throw away your changes? "));
            /* TRANSLATORS: translate this letter according to the shortcut
             * letter y)es */
            if (keymatch(getch(), gettext("y"))) {
              return -1;
            }
            dialogscreen(parser, token, filename, forbidden, wlst);
            break;
          } else {
            return -1;
          }
        }
      }
    }
  }
  return 0;
}

int interactive_line(TextParser* parser,
                     Hunspell** pMS,
                     char* filename,
                     FILE* tempfile) {
  int dialogexit = 0;
  int info = 0;
  int d = 0;
  std::string token;
  while (parser->next_token(token)) {
    if (!check_token(parser, pMS, &d, token, &info, nullptr)) {
      std::vector<std::string> wlst;
      dialogscreen(parser, token, filename, info, wlst);  // preview
      refresh();
      wlst = suggest_token(parser, pMS[d], dic_enc[d], token, info);
      if (wlst.empty()) {
        dialogexit = dialog(parser, pMS[d], token, filename, wlst, info);
      } else {
        for (auto& j : wlst) {
          j = chenc(j, dic_enc[d], io_enc);
        }
        dialogexit = dialog(parser, pMS[d], token, filename, wlst, info);
      }
    }
    if ((dialogexit == -1) || (dialogexit == 1))
      goto ki2;
  }

ki2:
  const std::string checked = parser->get_line();
  fwrite(checked.data(), 1, checked.size(), tempfile);
  return dialogexit;
}

void interactive_interface(Hunspell** pMS, char* filename, int format) {
  char buf[MAXLNLEN];
  char* odffilename = nullptr;
  char* odftmpdir = nullptr;  // external zip works only with temporary directories
                              // (option -j)

  FILE* text = fopen(filename, "r");
  if (!text) {
    perror(gettext("Can't open inputfile"));
    endwin();
    exit(1);
  }

  int dialogexit;
  int check = 1;

  const char* extension = basename(filename, '.');
  TextParser* parser = get_parser(format, extension, pMS[0]);
  char tmpdirtemplate[] = "/tmp/hunspellXXXXXX";

  bool bZippedOdf = is_zipped_odf(parser, extension);
  // access content.xml of ODF
  if (bZippedOdf) {
    odftmpdir = mymkdtemp(tmpdirtemplate);
    if (!odftmpdir) {
      perror(gettext("Can't create tmp dir"));
      endwin();
      exit(1);
    }
    fclose(text);
    if (!secure_filename(filename)) {
      fprintf(stderr, gettext("Can't open %s.\n"), filename);
      endwin();
      (void)system((std::string("rmdir \"") + odftmpdir + "\"").c_str());
      exit(1);
    }
    // break 1-line XML of zipped ODT documents at </style:style> and </text:p>
    // to avoid tokenization problems (fgets could stop within an XML tag)
    std::ostringstream sbuf;
    sbuf << "unzip -p \"" << file_operand(filename) << "\" content.xml | sed "
            "\"s/\\(<\\/text:p>\\|<\\/style:style>\\)\\(.\\)/\\1\\n\\2/g\" "
            ">" << odftmpdir << "/content.xml";
    if (system(sbuf.str().c_str()) != 0) {
      perror(gettext("Can't open inputfile"));
      endwin();
      (void)system((std::string("rmdir \"") + odftmpdir + "\"").c_str());
      exit(1);
    }
    odffilename = filename;
    std::string file(odftmpdir);
    file.append("/content.xml");
    filename = mystrdup(file.c_str());
    text = fopen(filename, "r");
    if (!text) {
      perror(gettext("Can't open inputfile"));
      endwin();
      (void)system((std::string("rmdir \"") + odftmpdir + "\"").c_str());
      exit(1);
    }
  }

  FILE* tempfile = tmpfile();

  if (!tempfile) {
    perror(gettext("Can't create tempfile"));
    delete parser;
    fclose(text);
    endwin();
    exit(1);
  }

  std::string line;
  while (read_line(text, line)) {
    if (!feof(text))
      line.push_back('\n');
    if (check) {
      parser->put_line(line);
      dialogexit = interactive_line(
          parser, pMS, odffilename ? odffilename : filename, tempfile);
      switch (dialogexit) {
        case -1: {
          clear();
          refresh();
          fclose(tempfile);  // automatically deleted when closed
          if (bZippedOdf) {
            if (remove(filename) != 0) {
              perror("temp file delete failed");
            }
            std::ostringstream sbuf;
            sbuf << "rmdir \"" << odftmpdir << "\"";
            if (system(sbuf.str().c_str()) != 0) {
              perror("temp dir delete failed");
            }
            free(filename);
          }
          endwin();
          exit(0);
        }
        case 1: {
          check = 0;
        }
      }
    } else {
      fwrite(line.data(), 1, line.size(), tempfile);
    }
  }
  fclose(text);

  if (modified) {
    rewind(tempfile);
    text = fopen(filename, "wb");
    if (text == nullptr)
      perror(gettext("Can't open outputfile"));
    else {
      size_t n;
      while ((n = fread(buf, 1, MAXLNLEN, tempfile)) > 0) {
        if (fwrite(buf, 1, n, text) != n)
          perror("write failed");
      }
      fclose(text);
      if (bZippedOdf && odffilename && secure_filename(odffilename)) {
        std::ostringstream sbuf;
        sbuf << "zip -j \"" << file_operand(odffilename) << "\" \"" << file_operand(filename)
             << "\"";
        if (system(sbuf.str().c_str()) != 0)
          perror("write failed");
      }
    }
  }

  if (bZippedOdf) {
    if (remove(filename) != 0) {
      perror("temp file delete failed");
    }
    std::ostringstream sbuf;
    sbuf << "rmdir \"" << odftmpdir << "\"";
    if (system(sbuf.str().c_str()) != 0) {
      perror("temp dir delete failed");
    }
    free(filename);
  }

  delete parser;
  fclose(tempfile);  // automatically deleted when closed
}

#endif

char* exist2(char* dir, int len, const char* name, const char* ext) {
  std::string buf;
  const char* sep = (len == 0) ? "" : DIRSEP;
  buf.assign(dir, len);
  buf.append(sep);
  buf.append(name);
  buf.append(ext);
  if (exist(buf.c_str()))
    return mystrdup(buf.c_str());
  buf.append(HZIP_EXTENSION);
  if (exist(buf.c_str())) {
    buf.erase(buf.size() - strlen(HZIP_EXTENSION));
    return mystrdup(buf.c_str());
  }
  return nullptr;
}

// the dict-* subfolders of a LibreOffice share/extensions folder, sorted by name
std::vector<std::string> list_dict_extensions(const std::string& dir) {
  std::vector<std::string> subdirs;
#if !defined(_WIN32) || defined(__MINGW32__)
  DIR* d = opendir(dir.c_str());
  if (!d)
    return subdirs;
  struct dirent* de;
  while ((de = readdir(d))) {
    if (strncmp(de->d_name, "dict-", 5) != 0)
      continue;
    std::string entry = dir + DIRSEP + de->d_name;
    struct stat st;
    if (stat(entry.c_str(), &st) == 0 && S_ISDIR(st.st_mode))
      subdirs.push_back(std::move(entry));
  }
  closedir(d);
#else
  WIN32_FIND_DATA de;
  HANDLE handle = FindFirstFile((dir + DIRSEP + "dict-*").c_str(), &de);
  if (handle == INVALID_HANDLE_VALUE)
    return subdirs;
  do {
    if (de.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      subdirs.push_back(dir + DIRSEP + de.cFileName);
  } while (FindNextFile(handle, &de));
  FindClose(handle);
#endif
  std::sort(subdirs.begin(), subdirs.end());
  return subdirs;
}

#ifdef _WIN32
// the share folder beside the folder of this executable, so C:\msys64\mingw64\share for
// C:\msys64\mingw64\bin\hunspell.exe
std::string exe_datadir() {
  char exe[MAX_PATH];
  DWORD len = GetModuleFileNameA(nullptr, exe, MAX_PATH);
  if (len == 0 || len == MAX_PATH)
    return std::string();
  std::string dir(exe, len);
  for (int i = 0; i < 2; ++i) {
    size_t sep = dir.find_last_of("\\/");
    if (sep == std::string::npos)
      return std::string();
    dir.resize(sep);
  }
  return dir + "\\share";
}
#endif

int listdicpath(char* dir, size_t len) {
  std::string buf;
  const char* sep = (len == 0) ? "" : DIRSEP;
  buf.assign(dir, len);
  buf.append(sep);
#if !defined(_WIN32) || defined(__MINGW32__)
  DIR* d = opendir(buf.c_str());
  if (!d)
    return 0;
  struct dirent* de;
  while ((de = readdir(d))) {
    if (strncmp(de->d_name, "hyph_", 5) == 0)  // hyphenation tables, not spell dicts
      continue;
    len = strlen(de->d_name);
    if ((len > 4 && strcmp(de->d_name + len - 4, ".dic") == 0) ||
        (len > 7 && strcmp(de->d_name + len - 7, ".dic.hz") == 0)) {
      char* s = mystrdup(de->d_name);
      s[len - ((s[len - 1] == 'z') ? 7 : 4)] = '\0';
      fprintf(stderr, "%s%s\n", buf.c_str(), s);
      free(s);
    }
  }
  closedir(d);
#else  // _WIN32  || __MINGW32__
  WIN32_FIND_DATA de;
  HANDLE handle = FindFirstFile((buf + "*").c_str(), &de);
  if (handle == INVALID_HANDLE_VALUE)
    return 0;
  do {
    const char *name = de.cFileName;
    if (de.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)
      continue;
    if (name[0] == '.')  // skip ".", "..", and dotfiles
      continue;
    if (de.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      continue;
    if (strncmp(name, "hyph_", 5) == 0)  // hyphenation tables, not spell dicts
      continue;
    len = strlen(name);
    bool is_hz = len > 7 && strcmp(name + len - 7, ".dic.hz") == 0;
    bool is_dic = len > 4 && strcmp(name + len - 4, ".dic") == 0;
    if (is_hz || is_dic) {
      std::string s(name, len - (is_hz ? 7 : 4));
      fprintf(stderr, "%s%s\n", buf.c_str(), s.c_str());
    }
  } while (FindNextFile(handle, &de));
  FindClose(handle);
#endif  // _WIN32  || __MINGW32__
  return 1;
}

bool is_absolute_path(const char* name) {
#ifdef _WIN32
  return *name == '\\' || *name == '/' || (*name && name[1] == ':');
#else
  return *name == '/';
#endif
}

// search existing path for file "name + ext"
char* search(char* begin, char* name, const char* ext) {
  if (name && is_absolute_path(name))
    return exist2(begin, 0, name, ext);
  char* end = begin;
  while (true) {
    while (!((*end == *PATHSEP) || (*end == '\0')))
      end++;
    char* res = nullptr;
    if (name) {
      res = exist2(begin, int(end - begin), name, ext);
    } else {
      listdicpath(begin, end - begin);
    }
    if ((*end == '\0') || res)
      return res;
    end++;
    begin = end;
  }
}

int main(int argc, char** argv) {
  std::string buf;
  Hunspell* pMS[DMAX];
  char* key = nullptr;
  int arg_files = -1;  // first filename argumentum position in argv
  int format = FMT_TEXT;
  int argstate = 0;

#ifdef HAVE_LOCALE_H
  setlocale(LC_ALL, "");
#endif
#ifdef HAVE_LANGINFO_H
  ui_enc = nl_langinfo(CODESET);
#endif
  textdomain("hunspell"); //for gettext

#ifdef HAVE_READLINE
  rl_set_key("\x1b\x1b", rl_escape, rl_get_keymap());
  rl_bind_key('\t', rl_insert);
#endif

#ifdef LOG
  log("START");
#endif

  print_filename = false;

  for (int i = 1; i < argc; i++) {
#ifdef LOG
    log(argv[i]);
#endif

    if (argstate == 1) {
      if (dicname)
        free(dicname);
      dicname = mystrdup(argv[i]);
      argstate = 0;
    } else if (argstate == 2) {
      if (privdicname)
        free(privdicname);
      privdicname = mystrdup(argv[i]);
      argstate = 0;
    } else if (argstate == 3) {
      io_enc = argv[i];
      argstate = 0;
    } else if (argstate == 4) {
      key = argv[i];
      argstate = 0;
    } else if (strcmp(argv[i], "-d") == 0)
      argstate = 1;
    else if (strcmp(argv[i], "-p") == 0)
      argstate = 2;
    else if (strcmp(argv[i], "-i") == 0)
      argstate = 3;
    else if (strcmp(argv[i], "-P") == 0)
      argstate = 4;
    else if ((strcmp(argv[i], "-h") == 0) || (strcmp(argv[i], "--help") == 0)) {
      fprintf(stderr, "%s", gettext("Usage: hunspell [OPTION]... [FILE]...\n"));
      fprintf(stderr, "%s", gettext("Check spelling of each FILE. Without FILE, "
                              "check standard input.\n\n"));
      fprintf(stderr, "%s", gettext("  -1\t\tcheck only first field in lines "
                              "(delimiter = tabulator)\n"));
      fprintf(stderr, "%s", gettext("  -a\t\tIspell's pipe interface\n"));
      fprintf(stderr, "%s", gettext("  --check-url\tcheck URLs, e-mail addresses and "
                              "directory paths\n"));
      fprintf(
          stderr, "%s",
          gettext(
              "  --check-apostrophe\tcheck Unicode typographic apostrophe\n"));
      fprintf(stderr, "%s",
              gettext("  -d d[,d2,...]\tuse d (d2 etc.) dictionaries\n"));
      fprintf(stderr, "%s", gettext("  -D\t\tshow available dictionaries\n"));
      fprintf(stderr, "%s", gettext("  -F\t\talways print file names\n"));
      fprintf(stderr, "%s", gettext("  -G\t\tprint only correct words or lines\n"));
      fprintf(stderr, "%s", gettext("  -h, --help\tdisplay this help and exit\n"));
      fprintf(stderr, "%s", gettext("  -H\t\tHTML input file format\n"));
      fprintf(stderr, "%s", gettext("  -i enc\tinput encoding\n"));
      fprintf(stderr, "%s", gettext("  -l\t\tprint misspelled words\n"));
      fprintf(stderr, "%s", gettext("  -L\t\tprint lines with misspelled words\n"));
      fprintf(stderr, "%s",
              gettext("  -m \t\tanalyze the words of the input text\n"));
      fprintf(stderr, "%s", gettext("  -n\t\tnroff/troff input file format\n"));
      fprintf(
          stderr, "%s",
          gettext(
              "  -O\t\tOpenDocument (ODF or Flat ODF) input file format\n"));
      fprintf(stderr, "%s", gettext("  -p dict\tset dict custom dictionary\n"));
      fprintf(stderr, "%s",
              gettext("  --no-default-personal\n\t\tdon't use the default personal "
                      "dictionary\n"));
      fprintf(stderr, "%s",
              gettext("  -r\t\twarn of the potential mistakes (rare words)\n"));
      fprintf(
          stderr, "%s",
          gettext("  -P password\tset password for encrypted dictionaries\n"));
      fprintf(stderr, "%s", gettext("  -s \t\tstem the words of the input text\n"));
      fprintf(stderr, "%s", gettext("  -S \t\tsuffix words of the input text\n"));
      fprintf(stderr, "%s", gettext("  -t\t\tTeX/LaTeX input file format\n"));
      fprintf(stderr, "%s",
              gettext("  --trace\treport how each input word was decided\n"));
      fprintf(stderr, "%s",
              gettext("  -u\t\tprint the line number, misspelled word and first "
                      "suggestion\n"));
      fprintf(stderr, "%s",
              gettext("  -U\t\tprint the input text with each misspelled word "
                      "replaced by its\n\t\tfirst suggestion\n"));
      fprintf(stderr, "%s",
              gettext("  -u3\t\tprint the file name and line number with each "
                      "misspelled word\n"));
      fprintf(stderr, "%s",
              gettext("  -u4\t\tprint misspelled words and first suggestion, "
                      "with location\n"));
      fprintf(stderr, "%s", gettext("  -v, --version\tprint version number\n"));
      fprintf(stderr, "%s",
              gettext("  -vv\t\tprint Ispell compatible version number\n"));
      fprintf(stderr, "%s", gettext("  -w\t\tprint misspelled words (= lines) from "
                              "one word/line input.\n"));
      fprintf(stderr, "%s", gettext("  -X\t\tXML input file format\n\n"));
      fprintf(
          stderr, "%s",
          gettext(
              "Example: hunspell -d en_US file.txt    # interactive spelling\n"
              "         hunspell -i utf-8 file.txt    # check UTF-8 encoded "
              "file\n"
              "         hunspell -l -- *.odt          # print misspelled words "
              "of ODF files\n\n"
              "         # Quick fix of ODF documents by personal dictionary "
              "creation\n\n"
              "         # 1 Make a reduced list from misspelled and unknown "
              "words:\n\n"
              "         hunspell -l -- *.odt | sort | uniq >words\n\n"
              "         # 2 Delete misspelled words of the file by a text "
              "editor.\n"
              "         # 3 Use this personal dictionary to fix the deleted "
              "words:\n\n"
              "         hunspell -p words -- *.odt\n\n"));
      fprintf(stderr, "%s", gettext("Bug reports: http://hunspell.github.io/\n"));
      exit(0);
    } else if ((strcmp(argv[i], "-vv") == 0) || (strcmp(argv[i], "-v") == 0) ||
               (strcmp(argv[i], "--version") == 0)) {
      fprintf(stdout, "%s", gettext(HUNSPELL_PIPE_HEADING));
      fprintf(stdout, "\n");
      if (strcmp(argv[i], "-vv") != 0) {
        fprintf(stdout, "%s",
                gettext("\nCopyright (C) 2002-2022 L\303\241szl\303\263 "
                        "N\303\251meth. License: MPL/GPL/LGPL.\n\n"
                        "Based on OpenOffice.org's Myspell library.\n"
                        "Myspell's copyright (C) Kevin Hendricks, 2001-2002, "
                        "License: BSD.\n\n"));
        fprintf(stdout, "%s", gettext("This is free software; see the source for "
                                "copying conditions.  There is NO\n"
                                "warranty; not even for MERCHANTABILITY or "
                                "FITNESS FOR A PARTICULAR PURPOSE,\n"
                                "to the extent permitted by law.\n"));
      }
      exit(0);
    } else if ((strcmp(argv[i], "-a") == 0)) {
      filter_mode = PIPE;
    } else if ((strcmp(argv[i], "-m") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell:   Make possible root/affix combinations that aren't in the
       dictionary.
       hunspell: Analyze the words of the input text
      */
      if (filter_mode != PIPE)
        filter_mode = ANALYZE;
    } else if ((strcmp(argv[i], "--trace") == 0)) {
      printtrace = 1;
    } else if ((strcmp(argv[i], "--no-default-personal") == 0)) {
      nodefaultprivdic = 1;
    } else if ((strcmp(argv[i], "-s") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell:   Stop itself with a SIGTSTP signal after each line of input.
       hunspell: Stem the words of the input text
      */
      if (filter_mode != PIPE)
        filter_mode = STEM;
    } else if ((strcmp(argv[i], "-S") == 0)) {
      if (filter_mode != PIPE)
        filter_mode = SUFFIX;
    } else if ((strcmp(argv[i], "-t") == 0)) {
      format = FMT_LATEX;
    } else if ((strcmp(argv[i], "-n") == 0)) {
      format = FMT_MAN;
    } else if ((strcmp(argv[i], "-H") == 0)) {
      format = FMT_HTML;
    } else if ((strcmp(argv[i], "-X") == 0)) {
      format = FMT_XML;
    } else if ((strcmp(argv[i], "-O") == 0)) {
      format = FMT_ODF;
    } else if ((strcmp(argv[i], "-l") == 0)) {
      if (filter_mode == GREP || filter_mode == GREPSUGGEST)
        filter_mode = GREPONLY;
      else if (filter_mode != GREPONLY)
        filter_mode = BADWORD;
    } else if ((strcmp(argv[i], "-w") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell:   Specify additional characters that can be part of a word.
       hunspell: Print misspelled words (= lines) from one word/line input
      */
      if (filter_mode != PIPE)
        filter_mode = WORDFILTER;
    } else if ((strcmp(argv[i], "-L") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell:   Number of lines of context to be shown at the bottom of the
       screen
       hunspell: Print lines with misspelled words
      */
      if (filter_mode != PIPE) {
        if (filter_mode == GREPONLY || filter_mode == GREPSUGGEST)
          filter_mode = GREP;
        else if (filter_mode != GREP)
          filter_mode = BADLINE;
      }
    } else if ((strcmp(argv[i], "-u") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell: None
       hunspell: Show typical misspellings
      */
      if (filter_mode != PIPE)
        filter_mode = AUTO0;
    } else if ((strcmp(argv[i], "-U") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell: None
       hunspell: Automatic correction of typical misspellings to stdout
      */
      if (filter_mode != PIPE)
        filter_mode = AUTO;
    } else if ((strcmp(argv[i], "-u3") == 0)) {
      /*
       if -a was used, don't override, i.e. keep ispell compatibility
       ispell: None
       hunspell: Print typical misspellings in gcc error format
      */
      if (filter_mode != PIPE)
        filter_mode = AUTO3;
    } else if ((strcmp(argv[i], "-u4") == 0)) {
      if (filter_mode == BADWORD)
        filter_mode = GREPONLY;
      else if (filter_mode == BADLINE)
        filter_mode = GREP;
      else
        filter_mode = GREPSUGGEST;
    } else if ((strcmp(argv[i], "-F") == 0)) {
      print_filename = true;
    } else if ((strcmp(argv[i], "-G") == 0)) {
      printgood = 1;
    } else if ((strcmp(argv[i], "-1") == 0)) {
      format = FMT_FIRST;
    } else if ((strcmp(argv[i], "-D") == 0)) {
      showpath = 1;
    } else if ((strcmp(argv[i], "-r") == 0)) {
      warn = 1;
    } else if ((strcmp(argv[i], "--color") == 0)) {
      grep_color = true;
      read_colors("HUNSPELL_COLORS") || read_colors("GREP_COLORS");
    } else if ((strcmp(argv[i], "--check-url") == 0)) {
      checkurl = 1;
    } else if ((strcmp(argv[i], "--check-apostrophe") == 0)) {
      checkapos = 1;
    } else if (strcmp(argv[i], "--") == 0) {
      if (i + 1 < argc)
        arg_files = i + 1;
      break;
    } else if ((argv[i][0] != '-') && (argv[i][0] != '\0')) {
      // every argument from the first file on is a file
      arg_files = i;
      break;
    }
  }

  // check the first file before the slow dictionary load
  if (arg_files != -1 && !exist(argv[arg_files])) {
    fprintf(stderr, gettext("Can't open %s.\n"), argv[arg_files]);
#ifdef HAVE_CURSES_H
    endwin();
#endif
    exit(1);
  }

  print_filename = print_filename || ((arg_files > 0) && (argc - arg_files > 1));

  if (printgood && (filter_mode == NORMAL))
    filter_mode = BADWORD;

  // The trace decorates whatever the other options asked for, and on its own
  // it just checks each word.
  if (printtrace && (filter_mode == NORMAL))
    filter_mode = TRACE;

  if (!dicname) {
    if (!(dicname = getenv("DICTIONARY"))) {
      /*
       * Search in order of LC_ALL, LC_MESSAGES &
       * LANG
      */
      const char* tests[] = {"LC_ALL", "LC_MESSAGES", "LANG"};
      dicname = nullptr;
      for (auto& test : tests) {
        const char* v = getenv(test);
        if (v && *v != '\0') {
          dicname = mystrdup(v);
          char* dot = strchr(dicname, '.');
          if (dot)
            *dot = '\0';
          char* at = strchr(dicname, '@');
          if (at)
            *at = '\0';
          break;
        }
      }

      if (dicname &&
          ((strcmp(dicname, "C") == 0) || (strcmp(dicname, "POSIX") == 0))) {
        free(dicname);
        dicname = mystrdup("en_US");
      }

      if (!dicname) {
        dicname = mystrdup("en_US");
      }
    } else {
      dicname = mystrdup(dicname);
    }
  }

  {
    std::string path_std_str = ".";
    path_std_str.append(PATHSEP); // <- check path in local directory
    path_std_str.append(PATHSEP); // <- check path in root directory
    std::vector<std::string> dirs;
    // each entry of a PATHSEP separated list, in order, once
    auto add_dirs = [&dirs](const std::string& list, const char* suffix,
                           bool absolute_only = false) {
      size_t start = 0;
      while (start <= list.size()) {
        size_t end = list.find(PATHSEP, start);
        if (end == std::string::npos)
          end = list.size();
        if (end > start && (!absolute_only || list[start] == '/')) {
          std::string dir = list.substr(start, end - start) + suffix;
          if (std::find(dirs.begin(), dirs.end(), dir) == dirs.end())
            dirs.push_back(std::move(dir));
        }
        start = end + 1;
      }
    };
    if (getenv("DICPATH")) {
      add_dirs(getenv("DICPATH"), "");
    }
#ifndef _WIN32
    // XDG Base Directory Specification: relative entries are invalid, and an unset or empty
    // variable means its default, ~/.local/share or /usr/local/share:/usr/share
    const char* xdg_data_home = getenv("XDG_DATA_HOME");
    if (xdg_data_home && *xdg_data_home == '/')
      add_dirs(xdg_data_home, "/hunspell");
    else if (HOME)
      add_dirs(std::string(HOME) + "/.local/share", "/hunspell");
    const char* xdg_data_dirs = getenv("XDG_DATA_DIRS");
    add_dirs(xdg_data_dirs && *xdg_data_dirs ? xdg_data_dirs : "/usr/local/share:/usr/share",
             "/hunspell", true);
#endif
    add_dirs(LIBDIR, "");
#ifdef _WIN32
    std::string datadir = exe_datadir();
    if (!datadir.empty())
      add_dirs(datadir + "\\hunspell;" + datadir + "\\myspell;" + datadir + "\\myspell\\dicts", "");
#endif
#ifdef __APPLE__
    add_dirs("/Library/Spelling", "");
#endif
    if (HOME) {
#ifdef _WIN32
      add_dirs(std::string(HOME) + "\\AppData\\Roaming\\hunspell", "");
#endif
#ifdef __APPLE__
      add_dirs(std::string(HOME) + "/Library/Spelling", "");
#endif
      // LibreOffice installs each dictionary extension in its own share/extensions/dict-XX
      size_t first_lodir = dirs.size();
      add_dirs(LODIR, "");
      std::vector<std::string> lodirs(dirs.begin() + first_lodir, dirs.end());
      dirs.resize(first_lodir);
      for (const auto& lodir : lodirs) {
        for (const auto& extension : list_dict_extensions(lodir))
          add_dirs(extension, "");
      }
    }
    for (auto& dir : dirs) {
      path_std_str.append(dir).append(PATHSEP);
    }
    if (!dirs.empty())
      path_std_str.pop_back();
    path = mystrdup(path_std_str.c_str());
  }

  if (showpath) {
    fprintf(stderr, gettext("SEARCH PATH:\n%s\n"), path);
    fprintf(
        stderr, "%s",
        gettext(
            "AVAILABLE DICTIONARIES (path is not mandatory for -d option):\n"));
    search(path, nullptr, nullptr);
  }

  if (!privdicname)
    privdicname = mystrdup(getenv("WORDLIST"));

  char* dicplus = strchr(dicname, ',');
  if (dicplus)
    *dicplus = '\0';
  char* aff = search(path, dicname, ".aff");
  char* dic = search(path, dicname, ".dic");
  if (aff && dic) {
    if (showpath) {
      fprintf(stderr, gettext("LOADED DICTIONARY:\n%s\n%s\n"), aff, dic);
    }
    pMS[0] = new Hunspell(aff, dic, key);
    dic_enc[0] = pMS[0]->get_dict_encoding().c_str();
    dmax = 1;
    while (dicplus) {
      char* dicname2 = dicplus + 1;
      dicplus = strchr(dicname2, ',');
      if (dicplus)
        *dicplus = '\0';
      free(aff);
      free(dic);
      aff = search(path, dicname2, ".aff");
      dic = search(path, dicname2, ".dic");
      if (aff && dic) {
        if (dmax < DMAX) {
          pMS[dmax] = new Hunspell(aff, dic, key);
          dic_enc[dmax] = pMS[dmax]->get_dict_encoding().c_str();
          dmax++;
          if (showpath) {
            fprintf(stderr, gettext("LOADED DICTIONARY:\n%s\n%s\n"), aff, dic);
          }
        } else
          fprintf(stderr, gettext("error - %s exceeds dictionary limit.\n"),
                  dicname2);
      } else if (dic)
        pMS[dmax - 1]->add_dic(dic);
    }
  } else {
    fprintf(stderr, gettext("Can't open affix or dictionary files for "
                            "dictionary named \"%s\".\n"),
            dicname);
    exit(1);
  }

  if (showpath && -1 == arg_files) {
      exit(0);
  }

  if (printtrace) {
    for (int i = 0; i < dmax; ++i)
      pMS[i]->set_trace_callback(print_trace,
                                 const_cast<char*>(dic_enc[i]));
  }

  /* open the private dictionaries */
  if (HOME) {
    buf.assign(HOME);
#ifndef _WIN32
    buf.append("/");
#endif
    buf.append(DICBASENAME);
    buf.append(basename(dicname, DIRSEPCH));
    if (!nodefaultprivdic)
      load_privdic(buf.c_str(), pMS[0]);
    if (privdicname) {
      buf.assign(HOME);
#ifndef _WIN32
      buf.append("/");
#endif
      buf.append(privdicname);
      load_privdic(buf.c_str(), pMS[0]);
    }
  }

  // a personal dictionary named with -p is loaded as given, so it is
  // honoured even when no home directory is set
  if (privdicname)
    load_privdic(privdicname, pMS[0]);

  /*
     If in pipe mode, output pipe mode version string only when
     hunspell has properly been started.
     Emacs and may be others relies in the English version format.
     Do not gettextize.
  */
  if (filter_mode == PIPE) {
    fprintf(stdout, HUNSPELL_PIPE_HEADING);
    fflush(stdout);
  }

  if (arg_files == -1) {
    currentfilename = gettext("(standard input)");
    pipe_interface(pMS, format, stdin, nullptr);
  } else if (filter_mode != NORMAL) {
    for (int i = arg_files; i < argc; i++) {
      if (exist(argv[i])) {
        modified = 0;
        currentfilename = argv[i];
        FILE* f = fopen(argv[i], "r");
        pipe_interface(pMS, format, f, argv[i]);
        fclose(f);
      } else {
        fprintf(stderr, gettext("Can't open %s.\n"), argv[i]);
        exit(1);
      }
    }
  } else /*filter_mode == NORMAL*/ {
#ifdef HAVE_CURSES_H
    initscr();
    cbreak();
    noecho();
    nonl();
    intrflush(stdscr, FALSE);

    for (int i = arg_files; i < argc; i++) {
      if (exist(argv[i])) {
        modified = 0;
        interactive_interface(pMS, argv[i], format);
      } else {
        fprintf(stderr, gettext("Can't open %s.\n"), argv[i]);
        endwin();
        exit(1);
      }
    }

    clear();
    refresh();
    endwin();
#else
    fprintf(
        stderr, "%s",
        gettext(
            "Hunspell has been compiled without Ncurses user interface.\n"));
#endif
  }

  if (dicname)
    free(dicname);
  if (privdicname)
    free(privdicname);
  if (path)
    free(path);
  if (aff)
    free(aff);
  if (dic)
    free(dic);
  for (int i = 0; i < dmax; i++)
    delete pMS[i];
  return 0;
}

/* vim:set shiftwidth=4 softtabstop=4 expandtab: */
