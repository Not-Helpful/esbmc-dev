# census.gdb
# usage: gdb -x census.gdb --args <path-to-debug-esbmc> ./bug.cpp -I $INSTALLS/hpx/built-with-clang-24/include/ --no-abstracted-cpp-includes --no-library -fsized-deallocation --std=c++20
#
# Logs every virtual-call vptr request at clang_cpp_convert_bind.cpp:151:
#   OWNER      = declaring class of the virtual method (base_class_id, a std::string)
#   RECV-ID    = irep id of the receiver's type (symbol / pointer / struct ...)
#   RECV-IDENT = identifier when the receiver type is a symbol
#   RECV-SUB   = subtype identifier when the receiver type is a pointer (reference)

set pagination off
set confirm off
set logging file /tmp/census.txt
set logging overwrite on
set logging enabled on

dprintf clang_cpp_convert_bind.cpp:151,"OWNER=%s | RECV-ID=%s | RECV-IDENT=%s | RECV-SUB=%s\n", base_class_id.c_str(), base_deref.type().id().as_string().c_str(), base_deref.type().identifier().as_string().c_str(), base_deref.type().subtype().identifier().as_string().c_str()

run

# After the run, in a shell:
#   grep -c OWNER= /tmp/census.txt
#   awk -F' \\| ' '{o=$1; sub(/OWNER=/,"",o); i=$3; sub(/RECV-IDENT=/,"",i); s=$4; sub(/RECV-SUB=/,"",s); r=(i!=""?i:s); if (r!=o) print o " <== " r}' /tmp/census.txt | sort | uniq -c | sort -rn