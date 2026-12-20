# The Gen III test runner tested on itself (gen3/runner.c, gen3/selftest/): it must pass what is right and fail what
# is wrong, saying where. Run with cmake -P and given SELFTEST (gen3-selftest: the runner with selftest/SelfTest.c),
# FIXTURE (gen3-selftest-fixture) and SCRATCH (a folder of its own, emptied here). Needs no game file: the fixture
# program writes a reference, captures and a ROM file of made-up bytes.

file(REMOVE_RECURSE "${SCRATCH}")
file(MAKE_DIRECTORY "${SCRATCH}")

execute_process(COMMAND "${FIXTURE}" "${SCRATCH}/fixture" RESULT_VARIABLE result)
if(NOT result EQUAL 0)
    message(FATAL_ERROR "the fixture program failed (${result})")
endif()

set(reference "GEN3_REFERENCE=${SCRATCH}/fixture/reference")
set(bad_reference "GEN3_REFERENCE=${SCRATCH}/fixture/reference-bad")
set(files "GEN3_ROMS=${SCRATCH}/fixture/roms" "GEN3_CAPTURES=${SCRATCH}/fixture/captures")
set(nothing --unset=GEN3_REFERENCE --unset=GEN3_ROMS --unset=GEN3_CAPTURES)
set(failures "${SCRATCH}/out/failures")

# run(<what> <exit code expected> ENV <environment>... ARGS <arguments>...): runs the runner and leaves what it
# printed in OUTPUT. Fails unless it ended with the exit code expected.
function(run what expected)
    cmake_parse_arguments(run "" "" "ENV;ARGS" ${ARGN})
    execute_process(COMMAND "${CMAKE_COMMAND}" -E env ${nothing} ${run_ENV} "${SELFTEST}" --scratch "${SCRATCH}/out" ${run_ARGS}
        RESULT_VARIABLE result OUTPUT_VARIABLE output ERROR_VARIABLE errors)
    message("---- ${what}: gen3-selftest ${run_ARGS}\n${output}${errors}")
    if(NOT result EQUAL expected)
        message(FATAL_ERROR "${what}: exit code ${result}, expected ${expected}")
    endif()
    set(OUTPUT "${output}" PARENT_SCOPE)
    set(WHAT "${what}" PARENT_SCOPE)
endfunction()

# Fails unless OUTPUT holds <text> as it is (no regular expression).
function(expect_output text)
    string(FIND "${OUTPUT}" "${text}" at)
    if(at EQUAL -1)
        message(FATAL_ERROR "${WHAT}: the runner did not print \"${text}\"")
    endif()
endfunction()

function(expect_no_output text)
    string(FIND "${OUTPUT}" "${text}" at)
    if(NOT at EQUAL -1)
        message(FATAL_ERROR "${WHAT}: the runner printed \"${text}\"")
    endif()
endfunction()

function(expect_file path)
    if(NOT EXISTS "${path}")
        message(FATAL_ERROR "${WHAT}: no ${path}")
    endif()
endfunction()

function(expect_no_file path)
    if(EXISTS "${path}")
        message(FATAL_ERROR "${WHAT}: ${path} is there")
    endif()
endfunction()

# ---- what is right passes ----

run("what is right passes" 0 ENV ${reference} ${files} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack SelfTest.aReferenceTextEqualsItself
    SelfTest.everyAssertionPassesWhenItShould SelfTest.theFixtureRomLoadsByRelease SelfTest.aSnapCaptureIsTheWholeSlot
    SelfTest.aRamCaptureGoesToIwramAndEwram)
expect_output("6 tests: 6 passed, 0 failed, 0 skipped")
expect_output("ok     SelfTest.aReferencePictureEqualsItselfLoadedBack")
expect_no_output("FAIL")
expect_no_file("${failures}/SelfTest/gradient.actual.png")

# ---- one pixel changed: fails, names the pixel, writes the three pictures ----

run("one pixel changed" 1 ENV ${reference} ARGS SelfTest.onePixelChangedMustFail)
expect_output("FAIL SelfTest.onePixelChangedMustFail: picture SelfTest/gradient: 7x5, 1 of 35 pixels differ (0 only in the top byte)")
expect_output("first at (3, 2): expected FF5A6405, actual FF5A6505; all inside (3, 2)..(3, 2)")
expect_output("the test went on: the comparison gave 0")
expect_output("1 tests: 0 passed, 1 failed, 0 skipped")
expect_file("${failures}/SelfTest/gradient.actual.png")
expect_file("${failures}/SelfTest/gradient.expected.png")
expect_file("${failures}/SelfTest/gradient.diff.png")

# The same picture right again: the pictures of the failure are gone.
run("right again" 0 ENV ${reference} ARGS SelfTest.aReferencePictureEqualsItselfLoadedBack)
expect_no_file("${failures}/SelfTest/gradient.actual.png")
expect_no_file("${failures}/SelfTest/gradient.diff.png")

# All 32 bits are compared.
run("only the alpha changed" 1 ENV ${reference} ARGS SelfTest.onlyTheAlphaChangedMustFail)
expect_output("2 of 35 pixels differ (2 only in the top byte); first at (1, 1): expected 801E3202, actual FF1E3202; all inside (1, 1)..(6, 4)")

# ---- a wrong size, a missing key, a reference that is not what its manifest lists ----

run("a wrong size" 1 ENV ${reference} ARGS SelfTest.aWrongSizeMustFail)
expect_output("picture SelfTest/gradient: size: expected 7x5, actual 5x7")
expect_file("${failures}/SelfTest/gradient.actual.png")
expect_file("${failures}/SelfTest/gradient.expected.png")

run("a missing key" 1 ENV ${reference} ARGS SelfTest.aMissingKeyMustFail)
expect_output("picture SelfTest/no_such_picture: no reference")
expect_file("${failures}/SelfTest/no_such_picture.actual.png")

run("a damaged reference" 1 ENV ${bad_reference} ARGS SelfTest.aDamagedReferenceMustFail)
expect_output("picture SelfTest/damaged: ")
expect_output("the manifest lists")
expect_output("picture SelfTest/no_file: ")
expect_output("is in the manifest but cannot be read")

run("the reference checked file by file, good" 0 ENV ${reference} ARGS --verify-reference)
expect_output("2 pictures and 1 texts")
expect_output("; 0 bad")
run("the reference checked file by file, bad" 1 ENV ${bad_reference} ARGS --verify-reference)
expect_output("; 2 bad")

# ---- one failure does not stop the rest: of a test's pictures, of a run's tests ----

run("three pictures, the second off" 1 ENV ${reference} ARGS SelfTest.threePicturesTheSecondOffMustFailOnce)
expect_output("2 of 35 pixels differ (1 only in the top byte); first at (0, 0): expected FF000000, actual 00000000; all inside (0, 0)..(6, 4)")
expect_output("the three comparisons gave 1 0 1")

run("a failing test among passing ones" 1 ENV ${reference} ${files} ARGS "SelfTest.a*")
expect_output("FAILED SelfTest.aWrongSizeMustFail")
expect_output("FAILED SelfTest.aMissingKeyMustFail")
expect_output("FAILED SelfTest.aChangedTextMustFail")
expect_output("FAILED SelfTest.aFailedAssertionMustEndTheTest")
expect_output("FAILED SelfTest.aSnapCutShortMustFail")
expect_output("FAILED SelfTest.aDamagedReferenceMustFail")
expect_output("ok     SelfTest.aReferencePictureEqualsItselfLoadedBack")
expect_output("ok     SelfTest.aReferenceTextEqualsItself")
expect_output("ok     SelfTest.aSnapCaptureIsTheWholeSlot")
expect_output("ok     SelfTest.aRamCaptureGoesToIwramAndEwram")
expect_output("skip   SelfTest.aSkipMustSkip: nothing to test here")
expect_output("11 tests: 4 passed, 6 failed, 1 skipped")

# ---- texts, assertions, captures ----

run("a changed text" 1 ENV ${reference} ARGS SelfTest.aChangedTextMustFail)
expect_output("text SelfTest/words: 21 bytes, expected 20; first difference in line 2:")
expect_output("expected: two 2")
expect_output("actual:   two 22")
expect_file("${failures}/SelfTest/words.actual.txt")

run("a failed assertion" 1 ENV ${reference} ARGS SelfTest.aFailedAssertionMustEndTheTest)
expect_output("FAIL SelfTest.aFailedAssertionMustEndTheTest (SelfTest.c:")
expect_output(") [case 7]: expected 4, actual 5: 2 + 3")
expect_no_output("NOT REACHED")

run("differing ints" 1 ARGS SelfTest.differingIntsMustFail)
expect_output("at [1] expected 1, actual 5: values")

run("differing strings" 1 ARGS SelfTest.differingStringsMustFail)
expect_output("expected \"FIGHT\", actual \"BAG\"")

run("a snapshot cut short" 1 ENV ${files} ARGS SelfTest.aSnapCutShortMustFail)
expect_output("cut_short.snap is 100 bytes: a snapshot is 548880")
expect_no_output("NOT REACHED")

# ---- skips: counted as skipped (exit code 77), never as passed ----

run("a skip" 77 ENV ${reference} ARGS SelfTest.aSkipMustSkip)
expect_output("skip   SelfTest.aSkipMustSkip: nothing to test here")
expect_output("1 tests: 0 passed, 0 failed, 1 skipped")
expect_no_output("NOT REACHED")

run("no reference, no ROMs, no captures" 77 ARGS SelfTest.nothingToCompareWithMustSkip SelfTest.noRomMustSkip)
expect_output("the test went on to its end")
expect_output("skip   SelfTest.nothingToCompareWithMustSkip: GEN3_REFERENCE is not set, 2 pictures or texts not compared")
expect_output("skip   SelfTest.noRomMustSkip: the leafgreen ROM is not here (GEN3_ROMS)")
expect_output("2 tests: 0 passed, 0 failed, 2 skipped")
expect_no_output("NOT REACHED")

run("a skip beside a pass is a pass" 0 ENV ${reference} ARGS SelfTest.aSkipMustSkip SelfTest.aReferenceTextEqualsItself)
expect_output("2 tests: 1 passed, 0 failed, 1 skipped")

# ---- the coverage check ----

file(WRITE "${SCRATCH}/all.txt" "# every file of the fixture's reference\nSelfTest/   # a comment\n")
file(WRITE "${SCRATCH}/everything.txt" "*\n")
file(WRITE "${SCRATCH}/gradient.txt" "SelfTest/gradient\n")
file(WRITE "${SCRATCH}/misspelt.txt" "SelfTset/\n")
file(WRITE "${SCRATCH}/none.txt" "# nothing yet\n\n")

run("coverage: a prefix with a picture no test compared" 1 ENV ${reference} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack --coverage "${SCRATCH}/all.txt")
expect_output("3 files, 1 compared, 0 read as input only, 2 not used")
expect_output("NOT COMPARED: SelfTest/never_compared.pix")
expect_output("NOT COMPARED: SelfTest/words.txt")
expect_output("COVERAGE FAILED for \"SelfTest/\": 2 of its 3 reference files were not compared by any test")
expect_no_output("NOT COMPARED: SelfTest/gradient.pix")

run("coverage: every file" 1 ENV ${reference} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack SelfTest.aReferenceTextEqualsItself --coverage "${SCRATCH}/everything.txt")
expect_output("NOT COMPARED: SelfTest/never_compared.pix")
expect_output("COVERAGE FAILED for \"*\": 1 of its 3 reference files were not compared by any test")
expect_no_output("NOT COMPARED: SelfTest/words.txt")

run("coverage: a prefix all compared" 0 ENV ${reference} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack --coverage "${SCRATCH}/gradient.txt")
expect_output("coverage of \"SelfTest/gradient\": all 1 reference files used")

run("coverage: a misspelt prefix" 1 ENV ${reference} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack --coverage "${SCRATCH}/misspelt.txt")
expect_output("COVERAGE FAILED for \"SelfTset/\": no reference file starts with it")

run("coverage: nothing required yet" 0 ENV ${reference} ARGS
    SelfTest.aReferencePictureEqualsItselfLoadedBack --coverage "${SCRATCH}/none.txt")
expect_output("lists no prefix yet, nothing is required")

run("coverage: without a reference it is skipped" 77 ARGS
    SelfTest.everyAssertionPassesWhenItShould --coverage "${SCRATCH}/all.txt")

run("the files no test used, listed" 0 ENV ${reference} ARGS SelfTest.aReferenceTextEqualsItself --unused)
expect_output("not used: SelfTest/gradient.pix")
expect_output("not used: SelfTest/never_compared.pix")
expect_no_output("not used: SelfTest/words.txt")

# ---- the rest of the command line ----

run("no test of that name" 2 ENV ${reference} ARGS "SelfTest.noSuchTest*")
expect_output("no test matches")

run("the tests listed" 0 ARGS --list "SelfTest.aS*")
expect_output("SelfTest.aSkipMustSkip")
expect_output("SelfTest.aSnapCaptureIsTheWholeSlot")
expect_no_output("SelfTest.aWrongSizeMustFail")

run("a reference picture as a PNG" 0 ENV ${reference} ARGS --png SelfTest/gradient "${SCRATCH}/out/eyes/gradient.png")
expect_file("${SCRATCH}/out/eyes/gradient.png")

message("the runner passes what is right and fails what is wrong")
