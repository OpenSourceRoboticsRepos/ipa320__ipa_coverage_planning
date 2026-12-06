cmake_minimum_required(VERSION 3.0.2)
project(osrr_room_seg_demo)
add_compile_options(-std=c++11)
find_package(catkin REQUIRED COMPONENTS actionlib cv_bridge dynamic_reconfigure ipa_building_msgs ipa_room_segmentation roscpp roslib sensor_msgs)
find_package(OpenCV REQUIRED)
catkin_package()
# upstream evaluation code (precision/recall against ground truth) is not part of the
# ipa_room_segmentation library, so compile it directly from the upstream source tree
set(IPA_SEG_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../ipa_coverage_planning/ipa_room_segmentation)
include_directories(${IPA_SEG_DIR}/common/include ${IPA_SEG_DIR}/ros/include ${catkin_INCLUDE_DIRS} ${OpenCV_INCLUDE_DIRS})
add_executable(eval_subset src/eval_subset.cpp ${IPA_SEG_DIR}/common/src/evaluation_segmentation.cpp)
target_link_libraries(eval_subset ${catkin_LIBRARIES} ${OpenCV_LIBRARIES})
add_dependencies(eval_subset ${catkin_EXPORTED_TARGETS})
install(TARGETS eval_subset RUNTIME DESTINATION ${CATKIN_PACKAGE_BIN_DESTINATION})
