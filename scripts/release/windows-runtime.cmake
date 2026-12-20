cmake_minimum_required(VERSION 3.22)
file(GLOB executables "${STAGE}/bin/*.exe")
file(GLOB libraries "${STAGE}/bin/*.dll")
file(GET_RUNTIME_DEPENDENCIES EXECUTABLES ${executables} LIBRARIES ${libraries}
 RESOLVED_DEPENDENCIES_VAR resolved UNRESOLVED_DEPENDENCIES_VAR unresolved
 DIRECTORIES "${STAGE}/bin" "${BUILD}/Release" "${BUILD}"
 PRE_EXCLUDE_REGEXES "api-ms-.*" "ext-ms-.*"
 POST_EXCLUDE_REGEXES ".*[Ss][Yy][Ss][Tt][Ee][Mm]32.*" ".*[Ww][Ii][Nn][Ss][Xx][Ss].*")
if(unresolved)
 message(FATAL_ERROR "Missing installer runtime dependencies: ${unresolved}")
endif()
foreach(dll IN LISTS resolved)
 file(INSTALL "${dll}" DESTINATION "${STAGE}/bin" TYPE SHARED_LIBRARY)
endforeach()
