# Joins the engine and the libraries only it uses into one object whose other symbols
# are local (see CMakeLists.txt). cmake -DOUT= -DAPI= -DLINKER= -DOBJCOPY= -DWHOLE= -DLIBS=a|b|c -P join.cmake
string(REPLACE "|" ";" LIBS "${LIBS}")

# The functions of the API: a ps5_name( that a line of ps5_engine.h declares.
file(STRINGS ${API} LINES REGEX "^[a-z].*[ *]ps5_[a-z0-9_]+\\(")
set(KEEP "")
foreach(LINE ${LINES})
  string(REGEX MATCH "(ps5_[a-z0-9_]+)\\(" _ "${LINE}")
  string(APPEND KEEP "${CMAKE_MATCH_1}\n")
endforeach()
file(WRITE ${OUT}.keep "${KEEP}")

execute_process(COMMAND ${LINKER} -r -o ${OUT}.tmp --whole-archive ${WHOLE} --no-whole-archive
                        --start-group ${LIBS} --end-group
                RESULT_VARIABLE BAD)
if(BAD)
  message(FATAL_ERROR "the engine could not be joined")
endif()
execute_process(COMMAND ${OBJCOPY} --keep-global-symbols=${OUT}.keep ${OUT}.tmp ${OUT} RESULT_VARIABLE BAD)
file(REMOVE ${OUT}.tmp)
if(BAD)
  message(FATAL_ERROR "the engine's symbols could not be made local")
endif()
