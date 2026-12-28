cmake_minimum_required(VERSION 3.12)
project(can_test)

if(CMAKE_COMPILER_IS_GNUCXX OR CMAKE_CXX_COMPILER_ID MATCHES "Clang")
  add_compile_options(-Wall -Wextra -Wpedantic)
endif()

# Dependencies
find_package(ament_cmake REQUIRED)
find_package(rclcpp REQUIRED)
find_package(can_msgs REQUIRED)
find_package(Threads REQUIRED)

# CAN node
add_executable(can_node
  src/can_node.cpp
)

target_include_directories(can_node PUBLIC
  $<BUILD_INTERFACE:${CMAKE_CURRENT_SOURCE_DIR}/include>
  $<INSTALL_INTERFACE:include>
)

# Link dependencies
target_link_libraries(can_node PRIVATE
  rclcpp::rclcpp
  Threads::Threads
  can_msgs::can_msgs
)

# Install
install(
  TARGETS can_node
  DESTINATION lib/${PROJECT_NAME}
)

ament_package()