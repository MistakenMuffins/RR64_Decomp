#!/bin/bash
# Build the original compiler, egcs 1.1.0 (gcc 2.91.57), into tools/vendor/egcs-1.1.0.
#
#   bash tools/build_egcs.sh          (in WSL / Ubuntu; needs gcc-multilib, bison, make, patch, curl)
#
# Nobody ships a ready-made big-endian MIPS build, so this compiles the official source. It's built as
# a static 32-bit program, like the 1990s hosts it was written for. HOSTCC picks another host compiler.
# The fixes follow decompals/old-gcc (its gcc-2.91.60 build).
set -e
root="$(cd "$(dirname "$0")/.." && pwd)"
out="${1:-$root/tools/vendor/egcs-1.1.0}"
src="$root/tools/vendor/egcs-1.1b-src/egcs-1.1b.tar.bz2"
url=https://gcc.gnu.org/pub/gcc/old-releases/egcs/egcs-1.1b.tar.bz2
sha512=cf4c9effb2d49af0cb5bfec1da08e0e9a32a327b44e30b14f9f49a757c336907b4cefa398e564665e54ade39c58b9ece3e987730d543225d3096bce0a3081d62

if [ ! -f "$src" ]; then
    mkdir -p "$(dirname "$src")"
    curl -fL -o "$src" "$url"
fi
echo "$sha512  $src" | sha512sum -c -

work="$(mktemp -d /tmp/rr64egcs.XXXXXX)"
trap 'rm -rf "$work"' EXIT
python3 -c "import sys, tarfile; tarfile.open(sys.argv[1]).extractall(sys.argv[2], filter='data')" "$src" "$work"
cd "$work/egcs-1.1b"

# The host compiler no longer has varargs.h, or lets a cast be assigned to.
grep -rl 'include <varargs.h>' gcc libiberty | xargs sed -i 's/include <varargs.h>/include <stdarg.h>/g'
patch -u gcc/obstack.h <<'P'
--- obstack.h
+++ obstack.h
@@ -417,7 +417,8 @@
 ({ struct obstack *__o = (OBSTACK);					\
    if (__o->next_free + sizeof (void *) > __o->chunk_limit)		\
      _obstack_newchunk (__o, sizeof (void *));				\
-   *((void **)__o->next_free)++ = ((void *)datum);			\
+   *((void **)__o->next_free) = ((void *)datum);			\
+   __o->next_free += sizeof (void *);	\
    (void) 0; })
 
 # define obstack_int_grow(OBSTACK,datum)				\
P
# Big-endian by default, and support for section names.
python3 - gcc/config/mips/mips.h <<'P'
import sys
p = sys.argv[1]
t = open(p, encoding="latin-1").read()
a = "/* Default target_flags if no switches are specified  */\n"
b = "/* Target machine storage layout */\n"
assert t.count(a) == 1 and t.count(b) == 1
t = t.replace(a, "#define TARGET_ENDIAN_DEFAULT MASK_BIG_ENDIAN\n\n" + a)
t = t.replace(b, r'''#define ASM_OUTPUT_SECTION_NAME(F, DECL, NAME, RELOC) \
do { \
  extern FILE *asm_out_text_file; \
  if ((DECL) && TREE_CODE (DECL) == FUNCTION_DECL) \
    fprintf (asm_out_text_file, "\t.section %s,\"ax\",@progbits\n", (NAME)); \
  else if ((DECL) && DECL_READONLY_SECTION (DECL, RELOC)) \
    fprintf (F, "\t.section %s,\"a\",@progbits\n", (NAME)); \
  else \
    fprintf (F, "\t.section %s,\"aw\",@progbits\n", (NAME)); \
} while (0)

''' + b)
open(p, "w", encoding="latin-1", newline="\n").write(t)
P

# Keep make from regenerating shipped files.
touch gcc/configure libiberty/configure gcc/cstamp-h.in
sleep 1
touch gcc/c-parse.c gcc/c-parse.h gcc/c-gperf.h gcc/cexp.c gcc/objc/objc-parse.y gcc/objc/objc-parse.c

export CC="${HOSTCC:-gcc} -m32 -static -std=gnu89 -w -fpermissive"
flags="-O1 -fno-strict-aliasing -fwrapv -fcommon"
for d in libiberty gcc; do
    (cd $d && ./configure --target=mips-linux-gnu --prefix=/opt/cross --with-gnu-as \
        --host=i386-pc-linux --build=i386-pc-linux) >> "$work/log" 2>&1 || { tail -20 "$work/log"; exit 1; }
done
{ make -C libiberty CC="$CC" CFLAGS="$flags" -j8 &&
  make -C gcc CC="$CC" CFLAGS="$flags" LDFLAGS=-static -j8 cpp cc1 xgcc; } >> "$work/log" 2>&1 ||
    { grep -E 'rror' "$work/log" | tail -20; exit 1; }

mkdir -p "$out"
cp gcc/cc1 gcc/cpp "$out/"
cp gcc/xgcc "$out/gcc"
"$out/gcc" -B"$out/" -v 2>&1 | tail -1
