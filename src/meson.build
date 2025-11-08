fpf_sources = ['fpf.c']
fpf_c_args = []

if get_option('fpf_debug_log')
  fpf_c_args += ['-Ddebug=printf']
endif

executable('fpf', 
  fpf_sources,
  install : true,
  c_args : fpf_c_args,
  include_directories : g_include_dir)