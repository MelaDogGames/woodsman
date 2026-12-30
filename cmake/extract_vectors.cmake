execute_process(
    COMMAND "${LLVM_NM}" "${ELF_FILE}"
    OUTPUT_VARIABLE NM_OUTPUT
    RESULT_VARIABLE NM_RESULT
)

if(NOT NM_RESULT EQUAL 0)
    message(FATAL_ERROR "llvm-nm failed on ${ELF_FILE}")
endif()

# Match every line containing "Benchmark"
string(REGEX MATCHALL "[^\r\n]*Benchmark[^\r\n]*" MATCHED_LINES "${NM_OUTPUT}")

# Join matched lines with newlines and write to output file
string(JOIN "\n" OUTPUT_TEXT ${MATCHED_LINES})
if(NOT OUTPUT_TEXT STREQUAL "")
    set(OUTPUT_TEXT "${OUTPUT_TEXT}\n")
endif()

file(WRITE "${OUT_FILE}" "${OUTPUT_TEXT}")