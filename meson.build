project('fpf', 'c',
  version : '0.0.1',
  license : 'AGPL-3.0-or-later',
  default_options : ['c_std=c11'],
  meson_version: '>=1.1')

conf = configuration_data()
conf.set_quoted('PROJECT_VERSION', meson.project_version())
conf.set('FPF_DEBUG_LOG', get_option('fpf_debug_log'))
conf.set('FPF_BUFFER_SIZE', get_option('fpf_buffer_size'))
configure_file(output: 'config.h', configuration: conf)

g_include_dir = [ include_directories('.') ]

add_project_arguments('-D_GNU_SOURCE', language : 'c')

subdir('src')
subdir('tests')
