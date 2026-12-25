# Checks --export-cameras <prefix> --standard-views.
# Usage: cmake -DOPENSCAD=<binary> -DSCAD_DIR=<tests/data/scad> -DOUT=<directory> -P standard_views.cmake
file(REMOVE_RECURSE ${OUT})
file(MAKE_DIRECTORY ${OUT})
set(MODEL ${SCAD_DIR}/3D/misc/camera-tests-offcenter.scad)

function(run EXPECTED)
  execute_process(COMMAND ${OPENSCAD} ${ARGN} RESULT_VARIABLE RESULT ERROR_VARIABLE LOG)
  if(NOT RESULT EQUAL EXPECTED)
    message(FATAL_ERROR "openscad ${ARGN}: got ${RESULT}, expected ${EXPECTED}\n${LOG}")
  endif()
endfunction()

function(expect_files PREFIX)
  file(GLOB FOUND RELATIVE ${OUT} ${OUT}/${PREFIX}_*.png)
  set(WANTED ${ARGN})
  list(TRANSFORM WANTED PREPEND ${PREFIX}_)
  list(TRANSFORM WANTED APPEND .png)
  list(SORT FOUND)
  list(SORT WANTED)
  if(NOT "${FOUND}" STREQUAL "${WANTED}")
    message(FATAL_ERROR "expected ${WANTED}, found ${FOUND}")
  endif()
endfunction()

# Option directly before the input file: the default list must not swallow it.
run(0 --export-cameras ${OUT}/def --standard-views ${MODEL})
expect_files(def top front right iso)
run(0 ${MODEL} --export-cameras ${OUT}/all --standard-views=all --imgsize 200,100)
expect_files(all top bottom front back left right iso)

# A standard view is the same picture as a single --viewall --autocenter export.
run(0 ${MODEL} -o ${OUT}/single.png --camera=0,0,0,55,0,25,100 --viewall --autocenter --imgsize 200,100)
execute_process(COMMAND ${CMAKE_COMMAND} -E compare_files ${OUT}/single.png ${OUT}/all_iso.png
                RESULT_VARIABLE DIFFERENT)
if(DIFFERENT)
  message(FATAL_ERROR "all_iso.png differs from the --viewall --autocenter export")
endif()

# In addition to the camera() markers of the model, which keep their file names.
run(0 ${SCAD_DIR}/misc/camera-node.scad --export-cameras ${OUT}/mix --standard-views=top)
expect_files(mix 1 front plain top top_2)

# Errors
run(1 ${MODEL} --export-cameras ${OUT}/bad --standard-views=nonsense)
run(1 ${MODEL} --standard-views -o ${OUT}/bad.png)
file(WRITE ${OUT}/empty.scad "view(\"a\") cube(1);")
run(1 ${OUT}/empty.scad --export-cameras ${OUT}/empty --standard-views=top)
expect_files(empty)
run(0 ${OUT}/empty.scad --model-view a --export-cameras ${OUT}/view --standard-views=top)
expect_files(view top)
