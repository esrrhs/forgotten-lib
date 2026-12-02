cmake_minimum_required(VERSION 3.16)

project(TOOLS LANGUAGES C CXX)

# Warning flags stay inside tools/ so add_subdirectory consumers are not polluted.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    add_compile_options(
        -m64
        -Wall
        -gdwarf-2
        -Wno-unused-parameter
        -Wno-unused-variable
        -Wno-unused-function
        -Wno-unused-but-set-variable
        -Wno-misleading-indentation
        -Wno-class-memaccess
        -Wno-stringop-truncation
        $<$<CXX_COMPILER_ID:Clang>:-Wno-invalid-source-encoding>
    )
    add_compile_options("$<$<COMPILE_LANGUAGE:C>:-fwrapv>")
    add_compile_options("$<$<COMPILE_LANGUAGE:CXX>:-fwrapv>")
endif()

add_subdirectory(cmdcontroller)
add_subdirectory(shmclean)
add_subdirectory(fproxy)
