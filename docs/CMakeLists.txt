set(DOXYGEN_EXTRACT_ALL YES)
set(DOXYGEN_BUILTIN_STL_SUPPORT YES)

# Generate API documentation for the public RawBuffer header.
doxygen_add_docs(docs "${PROJECT_SOURCE_DIR}/include/rawbuffer" "${CMAKE_CURRENT_SOURCE_DIR}/mainpage.md"
		ALL
                WORKING_DIRECTORY "${PROJECT_SOURCE_DIR}/include"
                COMMENT "Building doxygen documentation")
