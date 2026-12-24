# yyjson 0.13.0, MIT licence, pinned to the exact commit of that release.
# Never go back to 0.12.0 or older: they have two published security problems.
include(FetchContent)
set(YYJSON_INSTALL OFF CACHE INTERNAL "")
set(YYJSON_DISABLE_FILE ON CACHE INTERNAL "")
set(YYJSON_DISABLE_UTILS ON CACHE INTERNAL "")
set(YYJSON_DISABLE_INCR_READER ON CACHE INTERNAL "")
set(YYJSON_DISABLE_NON_STANDARD ON CACHE INTERNAL "")
FetchContent_Declare(yyjson
    GIT_REPOSITORY https://github.com/ibireme/yyjson.git
    GIT_TAG 6447536015f3d600f3d65323b10976103b337ca7
    SYSTEM)
FetchContent_MakeAvailable(yyjson)

# Song files may come from strangers, so the memory checks have to see inside the library too.
if(ICONSEQUENCE_SANITIZER)
    target_compile_options(yyjson PRIVATE
        -fsanitize=${ICONSEQUENCE_SANITIZER} -fno-sanitize-recover=all -fno-omit-frame-pointer)
endif()
