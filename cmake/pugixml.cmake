include_guard()
include(FetchContent)

# XML parsing/writing. Keeps comments and unknown attributes as real nodes, which
# is what lets us round-trip a hand-authored pack without destroying it.
FetchContent_Declare(
    pugixml
    GIT_REPOSITORY https://github.com/zeux/pugixml.git
    GIT_TAG v1.16
)

set(PUGIXML_BUILD_TESTS OFF CACHE BOOL "" FORCE)

FetchContent_MakeAvailable(pugixml)

# One parse flag of ours, off unless asked for: an attribute may start right behind the quote that
# ends the one before it, a="1"b="2", as NanoXml, Pathing's parser, reads it. pugixml has no option
# for that. It is compiled from a copy with the flag put in; a pugixml whose text has moved fails
# here rather than building without it. The value is a bit none of pugixml's own flags use.
set(PUGIXML_CHECK "if (PUGI_IMPL_IS_CHARTYPE(*s, ct_start_symbol)) PUGI_IMPL_THROW_ERROR(status_bad_attribute, s)")
file(READ "${pugixml_SOURCE_DIR}/src/pugixml.cpp" PUGIXML_TEXT)
string(FIND "${PUGIXML_TEXT}" "${PUGIXML_CHECK}" at)
if(at EQUAL -1)
    message(FATAL_ERROR "pugixml.cpp no longer has:\n${PUGIXML_CHECK}")
endif()
string(REPLACE "${PUGIXML_CHECK}" "if (!PUGI_IMPL_OPTSET(MARKUS_PARSE_UNSPACED_ATTRIBUTES)) ${PUGIXML_CHECK}" PUGIXML_TEXT "${PUGIXML_TEXT}")
file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/pugixml_patched/pugixml.cpp" CONTENT "${PUGIXML_TEXT}" @ONLY)
set_property(TARGET pugixml-static PROPERTY SOURCES "${CMAKE_CURRENT_BINARY_DIR}/pugixml_patched/pugixml.cpp")
target_compile_definitions(pugixml-static PUBLIC MARKUS_PARSE_UNSPACED_ATTRIBUTES=0x8000)
