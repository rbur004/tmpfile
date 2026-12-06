# frozen_string_literal: true

require "mkmf"

dir_config('tmpfile') #optional include-path, optional lib-path

# Makes all symbols private by default to avoid unintended conflict
# with other gems. To explicitly export symbols you can use RUBY_FUNC_EXPORTED
# selectively, or entirely remove this flag.
append_cflags("-fvisibility=hidden")

abort "Missing tmpfile.h" unless have_header("tmpfile.h")
#abort "Missing libmy_c_lib" unless have_library("my_c_lib", "some_c_function")

create_makefile("tmpfile/tmpfile")
