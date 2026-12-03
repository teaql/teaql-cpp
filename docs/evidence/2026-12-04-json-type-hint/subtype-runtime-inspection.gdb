set pagination off
set confirm off
set debuginfod enabled off
set print elements 10
break teaql::decode_runtime_subtype
commands
  silent
  printf "FRAMEWORK_SUBTYPE_OWNER "
  print owner
  print identities
  print *identities._M_ptr[0]
  continue
end
run
