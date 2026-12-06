# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overview

ROS 1 (branch `noetic_dev`) metapackage from Fraunhofer IPA with floor-plan segmentation and coverage path planning, accompanying two ICRA papers:

- **ICRA 2016, "Room segmentation: survey, implementation, and analysis"** -> `ipa_room_segmentation/`
- ICRA 2018, "Indoor coverage path planning: survey, implementation, analysis" -> `ipa_room_exploration/`, `ipa_building_navigation/` (room sequence / TSP solvers)
- `ipa_building_msgs/` - actions/msgs/srvs shared by all (e.g. `MapSegmentation.action`)
- `ipa_coverage_planning/` - metapackage only

## ipa_room_segmentation architecture

- `common/src/*` -> static library `ipa_room_segmentation`; one class per algorithm, each exposing `segmentMap(...)`:
  1. `MorphologicalSegmentation` (iterative erosion), 2. `DistanceSegmentation` (distance-transform thresholds),
  3. `VoronoiSegmentation` (critical points on pruned Voronoi graph, derives from `AbstractVoronoiSegmentation`),
  4. `AdaboostClassifier` (semantic room/hallway labeling with simulated laser features, `features.cpp`, `raycasting.cpp`),
  5. `VoronoiRandomFieldSegmentation` (CRF over Voronoi nodes, AdaBoost weak responses as features, loopy BP via OpenGM).
  Plus `wavefront_region_growing`, `room_class`, `meanshift2d`, `clique_class`, `cv_boost_loader`.
- `ros/src/room_segmentation_server.cpp` - actionlib server `room_segmentation_server` (launched in namespace `room_segmentation`), algorithm and limits via params (`ros/launch/room_segmentation_action_server_params.yaml`) and dynamic_reconfigure (`cfg/RoomSegmentation.cfg`). Input: 8UC1 map, 0 = occupied, 255 = free. Output: 32SC1 label map (1..N) + room info.
- `ros/src/evaluation_numeric_properties.cpp` (`evaluation` node) - the paper's benchmark: 40 test maps x 5 algorithms, area/perimeter/compactness stats and precision/recall vs ground truth via `common/src/evaluation_segmentation.cpp` (not part of the library). Writes into `./room_segmentation/` (cwd, usually `~/.ros`).
- `ros/src/room_segmentation_client.cpp` - interactive client (opens `cv::imshow` windows).
- Data: `common/files/test_maps/*.png` (20 maps, with/without `_furnitures`, `_gt_segmentation.png` ground truth), pre-trained classifiers in `common/files/classifier_models/` (used unless `train_semantic`/`train_vrf` are true; trained models are written to `room_segmentation/classifier_models/` relative to cwd), training maps in `common/files/training_maps/`.
- Dependencies: OpenCV 4 (ml module for Boost), Boost, OpenMP, ROS `libdlib`, `opengm`, cv_bridge, actionlib, dynamic_reconfigure.

## Commands

```bash
# in a catkin workspace with this repo under src/
catkin_make -DCATKIN_WHITELIST_PACKAGES="ipa_building_msgs;ipa_room_segmentation"
roslaunch ipa_room_segmentation room_segmentation_action_server.launch
roslaunch ipa_room_segmentation room_segmentation_evaluation.launch   # full benchmark (ros/test/)
```

`ipa_room_exploration` additionally needs `cob_map_accessibility_analysis`, `libconcorde_tsp_solver`, COIN-OR (Cbc/Clp) - not built in the replication image.

## Docker (OSRR replication)

Untracked files: `Dockerfile`, `docker/run_demo.sh`, `docker/osrr_room_seg_demo/` (catkin package with `eval_subset`, a headless subset of the upstream evaluation node using the same dynamic_reconfigure settings and the upstream `EvaluationSegmentation` precision/recall code).

```bash
docker build --progress=plain -t osrr/ipa320__ipa_coverage_planning:demo .
docker run --rm --name osrr_ipaseg -e ROS_DOMAIN_ID=189 osrr/ipa320__ipa_coverage_planning:demo
# options: -e MAPS=lab_ipa,office_e -e ALGOS=1,2,3,4,5 -v $PWD/out:/out  (segmented PNGs, results.csv, server.log)
```

Base `ros:noetic-ros-base-focal`; builds `ipa_building_msgs`, `ipa_room_segmentation`, `osrr_room_seg_demo`. `run_demo.sh` starts roscore on port 11300+ROS_DOMAIN_ID, the action server launch file, then `eval_subset` in namespace `room_segmentation`; prints a per-map table and `[demo] RESULT: PASS|FAIL` (PASS = all runs succeed and each algorithm's mean macro recall and precision >= 0.5). CPU only.
