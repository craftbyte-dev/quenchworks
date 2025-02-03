# Warning flags shared by every quenchworks target.
function(quenchworks_warnings target)
  if(MSVC)
    target_compile_options(${target} PRIVATE /W4 /permissive- /utf-8 /EHsc)
    if(QUENCHWORKS_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE /WX)
    endif()
  else()
    target_compile_options(${target} PRIVATE
      -Wall
      -Wextra
      -Wpedantic
      -Wshadow
      -Wconversion
      -Wnon-virtual-dtor
      -Wold-style-cast
      -Woverloaded-virtual
      -Wimplicit-fallthrough)
    # -Wnull-dereference is left out: optimising builds of GCC 14 raise it on plain uses of
    # std::vector and stream iterators, where no null pointer can occur.
    if(QUENCHWORKS_WARNINGS_AS_ERRORS)
      target_compile_options(${target} PRIVATE -Werror)
    endif()
  endif()
endfunction()
