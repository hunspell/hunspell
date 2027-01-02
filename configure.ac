#                                               -*- Autoconf -*-
# Process this file with autoconf to produce a configure script.

AC_PREREQ([2.69])
# When bumping the package version below, also update -version-info in
# src/hunspell/Makefile.am per the libtool rules, and both VERSION values
# in CMakeLists.txt. See RELEASING.md.
AC_INIT([hunspell],[1.7.6],[https://github.com/hunspell/hunspell/issues],,[https://hunspell.github.io])
AC_CONFIG_SRCDIR([config.h.in])
AC_CONFIG_HEADERS([config.h])
AC_CANONICAL_HOST
AC_USE_SYSTEM_EXTENSIONS
AC_CONFIG_MACRO_DIRS([m4])
AM_INIT_AUTOMAKE([foreign])

# The major and minor parts form the .pc file library name. All three
# parts are substituted into the public hunversion.h header.
HUNSPELL_VERSION_MAJOR=`echo $VERSION | cut -d"." -f1`
HUNSPELL_VERSION_MINOR=`echo $VERSION | cut -d"." -f2`
HUNSPELL_VERSION_PATCH=`echo $VERSION | cut -d"." -f3`
AS_IF([test "x$enable_static" = xyes], [PC_CFLAGS=-DHUNSPELL_STATIC])
AC_SUBST(HUNSPELL_VERSION_MAJOR)
AC_SUBST(HUNSPELL_VERSION_MINOR)
AC_SUBST(HUNSPELL_VERSION_PATCH)
AC_SUBST(PC_CFLAGS)

# In-tree consumers need HUNSPELL_STATIC for static-only builds so the
# public headers skip the dllimport/dllexport annotations on Windows.
# The installed hunvisapi.h records it too, for consumers without pkg-config.
HUNSPELL_STATIC_ONLY=0
AS_IF([test "x$enable_shared" = xno], [
	HUNSPELL_STATIC_DEFINE=-DHUNSPELL_STATIC
	HUNSPELL_STATIC_ONLY=1
])
AC_SUBST(HUNSPELL_STATIC_DEFINE)
AC_SUBST(HUNSPELL_STATIC_ONLY)

# Checks for programs.
AC_PROG_CXX
AC_PROG_CC
LT_INIT
AC_PROG_AWK

AX_CXX_COMPILE_STDCXX([14], [noext], [mandatory])

# Checks for libraries.
AM_ICONV
AC_REQUIRE_AUX_FILE([tap-driver.sh])

# Checks for header files.
AC_CHECK_HEADERS([locale.h langinfo.h])

# Checks for typedefs, structures, and compiler characteristics.
gl_VISIBILITY

# Checks for library functions.

dnl internationalization macros
AM_GNU_GETTEXT_VERSION(0.20)
AM_GNU_GETTEXT([external])

AC_ARG_ENABLE([tools],
	[AS_HELP_STRING([--disable-tools],[build only the library, without the tools, their translations and the tests])],
	[],
	[enable_tools=yes]
)
AM_CONDITIONAL([BUILD_TOOLS], [test "x$enable_tools" != xno])

AC_ARG_ENABLE([tools-prefix],
	[AS_HELP_STRING([--disable-tools-prefix],[install hunspell-analyze, hunspell-chmorph, hunspell-munch and hunspell-unmunch without the hunspell- prefix])],
	[],
	[enable_tools_prefix=yes]
)
AS_IF([test "x$enable_tools_prefix" = xno],
	[program_transform_name="s/^hunspell-//;$program_transform_name"]
)

AC_ARG_ENABLE([werror],
	[AS_HELP_STRING([--enable-werror],[compile with -Wall -Wextra -Wconversion and treat warnings as errors])],
	[],
	[enable_werror=no]
)
AS_IF([test "x$enable_werror" != xno], [
	CXXFLAGS="$CXXFLAGS -Wall -Wextra -Wconversion -Werror"
])

AC_ARG_ENABLE([bounds-checks],
	[AS_HELP_STRING([--disable-bounds-checks],[do not check the bounds of strings and vectors at run time])],
	[],
	[enable_bounds_checks=yes]
)
# Let the C++ standard library stop the program at an access outside of a string,
# vector or array, instead of reading or writing other memory. The macros are for
# libstdc++, libc++ and MSVC, and older versions ignore them. CPPFLAGS comes last
# so that the user can choose another mode.
AS_IF([test "x$enable_bounds_checks" != xno], [
	CPPFLAGS="-D_GLIBCXX_ASSERTIONS -D_LIBCPP_HARDENING_MODE=_LIBCPP_HARDENING_MODE_FAST -D_MSVC_STL_HARDENING=1 $CPPFLAGS"
])

AC_ARG_WITH(warnings,[  --with-warnings         compile with warning messages],[
	AC_DEFINE(HUNSPELL_WARNING_ON,1,"Define if you need warning messages")
	CPPFLAGS="$CPPFLAGS -DHUNSPELL_WARNING_ON"
])

CURSESLIB=""
AC_ARG_WITH(
	[ui],
	[AS_HELP_STRING([--with-ui],[support Curses user interface])],
	[],
	[with_ui=no]
)
AS_IF([test "x$with_ui" != xno], [
	AC_CHECK_LIB([ncursesw],[initscr],[
		CURSESLIB=-lncursesw
        AC_CHECK_LIB([tinfow],[tgetent], [
            CURSESLIB="$CURSESLIB -ltinfow"
        ])
	],[AC_CHECK_LIB([curses],[initscr],[
		CURSESLIB=-lcurses
        AC_CHECK_LIB([tinfo],[tgetent], [
            CURSESLIB="$CURSESLIB -ltinfo"
        ])
	],[AC_CHECK_LIB([ncurses],[initscr],[
		CURSESLIB=-lncurses
        AC_CHECK_LIB([tinfo],[tgetent], [
            CURSESLIB="$CURSESLIB -ltinfo"
        ])
	])])])
   if test "$CURSESLIB" != "" ; then
	echo Compiling with curses user interface.
	AC_CHECK_HEADERS([curses.h])
	if test "$CURSESLIB" = "-lncursesw" ; then
		AC_CHECK_HEADERS([ncursesw/curses.h])
	else
		echo "No Unicode support on interactive console. (Install Ncursesw library.)"
	fi
	AC_DEFINE(HUNSPELL_WARNING_ON,1,"Define if you need warning messages")
   fi
])
AC_SUBST(CURSESLIB)

AC_ARG_WITH(
	[readline],
	[AS_HELP_STRING([--with-readline],[support fancy command input editing])],
	[],
	[with_readline=no]
)
READLINELIB=""
AS_IF([test "x$with_readline" != xno],
	[AC_CHECK_LIB([tinfow],[tgetent], [
		TERMLIB=-ltinfow
    ],[AC_CHECK_LIB([tinfo],[tgetent], [
		TERMLIB=-ltinfo
    ],[AC_CHECK_LIB([curses],[tgetent],[
		TERMLIB=-lcurses
	],[AC_CHECK_LIB([termcap],[tgetent],[
		TERMLIB=-ltermcap
	])])])])
	LDSAVE=$LDFLAGS
	LDFLAGS="$LDFLAGS $TERMLIB"
	AC_CHECK_LIB([readline],[readline],[
		AC_CHECK_DECL([rl_set_key],[
			READLINELIB="-lreadline $TERMLIB"
			echo Using the readline library.
			AC_DEFINE([HAVE_READLINE],[1],
			["Define if you have fancy command input editing with Readline"])
		],[],[
#include <stdio.h>
#include <readline/readline.h>
		])
	])
])
AC_SUBST(READLINELIB)

AC_CONFIG_FILES([
	Makefile
	hunspell.pc
	man/Makefile
	man/hu/Makefile
	po/Makefile.in
	src/Makefile
	src/hunspell/Makefile
	src/hunspell/hunvisapi.h
	src/hunspell/hunversion.h
	src/parsers/Makefile
	src/tools/Makefile
	tests/Makefile
	tests/suggestiontest/Makefile
])
AC_OUTPUT
