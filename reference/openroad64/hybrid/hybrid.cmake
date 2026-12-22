# Adds OpenRoad64's C++ to RoadRash64Recompiled's game executable.
# Included from RoadRash64Recompiled/native/CMakeLists.txt when
# OPENROAD64_HYBRID points here (tools/rr.py test sets this up).

get_filename_component(OPENROAD64_ROOT "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)

file(GLOB_RECURSE OPENROAD64_SOURCES CONFIGURE_DEPENDS
    "${OPENROAD64_ROOT}/src/game/*.cpp"
    "${OPENROAD64_ROOT}/hybrid/*.cpp")

target_sources(RoadRash64Recompiled PRIVATE ${OPENROAD64_SOURCES})
# Our headers only for our files, so nothing collides with the recomp's.
set_source_files_properties(${OPENROAD64_SOURCES} PROPERTIES
    INCLUDE_DIRECTORIES "${OPENROAD64_ROOT}/include;${OPENROAD64_ROOT}/hybrid")
target_compile_definitions(RoadRash64Recompiled PRIVATE OPENROAD64_HYBRID=1)
