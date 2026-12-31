file(READ "${INPUT}" hex HEX)
if(hex STREQUAL "")
    message(FATAL_ERROR "Empty resource: ${INPUT}")
endif()
get_filename_component(filename "${INPUT}" NAME)

# Short rows also work with MSVC's source line length limits.
string(REPEAT "[0-9a-f]" 32 row)
string(REGEX REPLACE "(${row})" "\\1\n" hex "${hex}")
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
file(WRITE "${OUTPUT}" "#include \"Assets.h\"
namespace assets {
static const unsigned char data[] = {
${bytes}
};
const Asset ${NAME}{\"${filename}\", data, sizeof(data)};
}
")
