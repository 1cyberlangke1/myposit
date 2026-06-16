# ============================================================================
# Tests — 每个类别一个独立可执行文件
# ============================================================================

# 辅助：添加一个测试
function(add_posit_test name)
  add_executable(${name} ${name}.cpp)
  target_link_libraries(${name} PRIVATE myposit_hdr)
  target_include_directories(${name} PRIVATE ${CMAKE_SOURCE_DIR}/include)
  add_test(NAME ${name} COMMAND ${name})
endfunction()

add_posit_test(test_special_values)
add_posit_test(test_comparison)
add_posit_test(test_conversion)
add_posit_test(test_arithmetic)
add_posit_test(test_multiword)
