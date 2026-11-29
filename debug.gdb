set pagination off
set logging file /tmp/census.txt
set logging overwrite on
set logging enabled on

break clang_cpp_convert_bind.cpp:151
commands
  silent
  printf "VPTR=%s | RECV-ID=%s | RECV-IDENT=%s\n", vtable_ptr_name.c_str(), base_deref.type().id().as_string().c_str(), base_deref.type().identifier().as_string().c_str()
  continue
end

run