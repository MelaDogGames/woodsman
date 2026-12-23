file(READ "${SRC}" CONTENT)

# Extract from "## License" to the end of README.md
string(FIND "${CONTENT}" "## License" LICENSE_POS)
if(NOT LICENSE_POS EQUAL -1)
    string(SUBSTRING "${CONTENT}" ${LICENSE_POS} -1 CONTENT)
endif()

# Write clean plain-text license next to the .d64 for digital releases
if(DEFINED TXT_DST)
    file(WRITE "${TXT_DST}" "${CONTENT}")
endif()

# Strip "## " markdown header and replace double quotes with single quotes
string(REPLACE "## " "" BASIC_CONTENT "${CONTENT}")
string(REPLACE "\"" "'" BASIC_CONTENT "${BASIC_CONTENT}")

# Replace any non-ASCII bytes (such as UTF-8 Ö/ö) with 'o'
string(REGEX REPLACE "[^ -~\r\n]" "o" BASIC_CONTENT "${BASIC_CONTENT}")

# Convert to lowercase so petcat encodes as unshifted PETSCII (C64 uppercase mode)
string(TOLOWER "${BASIC_CONTENT}" BASIC_CONTENT)
string(REPLACE "\r\n" "\n" BASIC_CONTENT "${BASIC_CONTENT}")

set(BAS_OUT "10 print chr$(147);\n")
set(LINE_NUM 20)
set(ROW_COUNT 0)

string(REPLACE "\n" ";" RAW_LINES "${BASIC_CONTENT}")
foreach(RAW_LINE IN LISTS RAW_LINES)
    while(TRUE)
        string(LENGTH "${RAW_LINE}" LEN)
        if(LEN LESS_EQUAL 38)
            set(CHUNK "${RAW_LINE}")
            set(RAW_LINE "")
        else()
            string(SUBSTRING "${RAW_LINE}" 0 38 HEAD)
            string(FIND "${HEAD}" " " SPACE_POS REVERSE)
            if(SPACE_POS GREATER 0)
                string(SUBSTRING "${RAW_LINE}" 0 ${SPACE_POS} CHUNK)
                math(EXPR NEXT_POS "${SPACE_POS} + 1")
                string(SUBSTRING "${RAW_LINE}" ${NEXT_POS} -1 RAW_LINE)
            else()
                set(CHUNK "${HEAD}")
                string(SUBSTRING "${RAW_LINE}" 38 -1 RAW_LINE)
            endif()
        endif()

        string(APPEND BAS_OUT "${LINE_NUM} print \"${CHUNK}\"\n")
        math(EXPR LINE_NUM "${LINE_NUM} + 10")
        math(EXPR ROW_COUNT "${ROW_COUNT} + 1")

        if(ROW_COUNT GREATER_EQUAL 22)
            string(APPEND BAS_OUT "${LINE_NUM} print:print \"[press space for more]\":wait 198,1:get a$:print chr$(147);\n")
            math(EXPR LINE_NUM "${LINE_NUM} + 10")
            set(ROW_COUNT 0)
        endif()

        string(LENGTH "${RAW_LINE}" REM_LEN)
        if(REM_LEN EQUAL 0)
            break()
        endif()
    endwhile()
endforeach()

file(WRITE "${BAS_DST}" "${BAS_OUT}")