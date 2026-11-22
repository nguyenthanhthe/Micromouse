# Post-build guard: fail the build if a heap allocator was linked into the
# image (the firmware is allocation-free by design; see in_chuoi() in xe/bluetooth.c).
#   cmake -DNM=<arm-none-eabi-nm> -DELF=<image.elf> -P check_no_heap.cmake
execute_process(COMMAND "${NM}" "${ELF}" OUTPUT_VARIABLE syms RESULT_VARIABLE rc)
if(NOT rc EQUAL 0)
    message(FATAL_ERROR "check_no_heap: '${NM}' failed on ${ELF}")
endif()
# C allocators plus the C++ ones: every operator new/delete overload is
# mangled with the _Znw/_Zna/_Zdl/_Zda prefix, so a prefix match covers all.
string(REGEX MATCH "[TtWw] _?(malloc|calloc|realloc|free|_malloc_r|_calloc_r|_realloc_r|_free_r|_Z(nw|na|dl|da))" hit "${syms}")
if(hit)
    message(FATAL_ERROR "check_no_heap: heap allocator linked into the image: ${hit}"
                        "Find the caller in mircomouse.map (Archive member included ...).")
endif()
message(STATUS "check_no_heap: no heap allocator in the image")
