add_executable(test-file-contents test-file-contents.cxx)
target_link_libraries(test-file-contents PRIVATE gdr::io::file)
target_compile_features(test-file-contents PRIVATE cxx_std_23)
add_test(NAME file-contents COMMAND test-file-contents)
