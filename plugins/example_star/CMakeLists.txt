# Пример плагина. Собирается вместе с проектом (NEXUS_BUILD_EXAMPLE_PLUGIN=ON) и нужен тестам.
add_library(nexus_example_star MODULE StarPlugin.cpp)
target_link_libraries(nexus_example_star PRIVATE nexus_core)
set_target_properties(nexus_example_star PROPERTIES OUTPUT_NAME "nexus_example_star" PREFIX "")
# Готовый плагин попадает в plugins/ рядом с программой; загрузится только после явного разрешения пользователем.
set_target_properties(nexus_example_star PROPERTIES LIBRARY_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins" RUNTIME_OUTPUT_DIRECTORY "${CMAKE_BINARY_DIR}/plugins")
