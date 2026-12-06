---
venue: ICRA
year: 2016
repo: ipa320__ipa_coverage_planning
url: https://github.com/ipa320/ipa_coverage_planning
commit: 986c183
paper: "Room segmentation: Survey, implementation, and analysis"
languages: C++
ros: ROS 1 Noetic
upstream_docker: none
replication_files: CLAUDE.md, Dockerfile, docker/run_demo.sh, docker/osrr_room_seg_demo/ (package.xml, CMakeLists.txt, src/eval_subset.cpp)
base_image: ros:noetic-ros-base-focal
gpu_required: "no"
data: bundled (common/files/test_maps with ground-truth segmentations, pre-trained AdaBoost/VRF classifier models)
demo: room_segmentation_server action server + headless evaluation client run all 5 algorithms (morphological, distance, Voronoi, semantic, VRF) on 4 bundled maps and score them against ground truth with the upstream EvaluationSegmentation code
run_command: docker build --progress=plain -t osrr/ipa320__ipa_coverage_planning:demo . && docker run --rm --name osrr_ipaseg -e ROS_DOMAIN_ID=189 osrr/ipa320__ipa_coverage_planning:demo
result: partial
result_detail: "4 maps x 5 algorithms = 20 segmentations, 0 failures; mean macro recall/precision morph 0.889/0.742, distance 0.870/0.891, Voronoi 0.805/0.880, semantic 0.833/0.752, VRF 0.866/0.819; RESULT: PASS"
fixes: none to upstream code; added a headless subset evaluation client (upstream evaluation node is hardcoded to 40 maps x 5 algorithms and upstream client opens imshow windows); client must run in namespace room_segmentation
image_size: 3.07 GB
build_minutes: 3
work_minutes: 25
date: "2026-12-06"
---

## Summary

ROS 1 Noetic implementation of the five room-segmentation algorithms surveyed in the ICRA 2016 paper (`ipa_room_segmentation` package, plus `ipa_building_msgs`). It builds cleanly in a `ros:noetic-ros-base-focal` image with apt packages only (`ros-noetic-libdlib`, `ros-noetic-opengm`, OpenCV 4, Boost). The demo starts the upstream action server and runs a headless subset of the paper's benchmark: 4 bundled test maps x 5 algorithms, scored against the bundled ground truth with the upstream precision/recall code. All 20 segmentations finished and gave plausible recall and precision (0.62 to 0.99 macro). CPU only, no GPU used.

## Repository

- Branch `noetic_dev`, HEAD 986c183. It is a metapackage: `ipa_room_segmentation` (ICRA 2016 paper), `ipa_room_exploration` + `ipa_building_navigation` (ICRA 2018 coverage paper), `ipa_building_msgs`.
- Algorithms in `ipa_room_segmentation/common/src` (static lib). The actionlib server is `ros/src/room_segmentation_server.cpp`. The paper's benchmark is the `evaluation` node (`ros/src/evaluation_numeric_properties.cpp`, 40 maps x 5 algorithms, precision/recall via `common/src/evaluation_segmentation.cpp`).
- Bundled data: 20 floor plans (+ furnished variants) with `_gt_segmentation.png`, pre-trained classifiers for the semantic (AdaBoost) and VRF methods. Training is off by default (AdaBoost/CRF, not neural networks), and the demo does not train.
- No upstream Dockerfile.

## Steps

1. Read the README, package.xml and CMakeLists. Only `ipa_building_msgs` and `ipa_room_segmentation` are needed for the 2016 paper. `ipa_room_exploration` needs extra deps (cob_map_accessibility_analysis, concorde, COIN-OR) and is left out via `CATKIN_WHITELIST_PACKAGES`.
2. The upstream `evaluation` node runs the full 40-map benchmark with hardcoded lists and no options, which would take far too long on CPU. The upstream client opens `cv::imshow` windows. So I wrote `docker/osrr_room_seg_demo/src/eval_subset.cpp`, a cut-down copy of the evaluation node with these properties:
   - It uses the same dynamic_reconfigure parameters for each algorithm.
   - The map and algorithm lists are parameters.
   - It computes precision/recall by compiling the upstream `evaluation_segmentation.cpp` directly.
   - It writes coloured segmentations and a `results.csv`, then prints `[demo] RESULT`.
3. Dockerfile: apt deps + catkin_make -j3. The first build succeeded (apt step 117 s, catkin 47 s).
4. First run: the client timed out with `action server not available`. The server is launched in namespace `room_segmentation` (upstream launch file), so I set `ROS_NAMESPACE=room_segmentation` for the client in `run_demo.sh`. After that, a 1-map run passed (44 s).
5. Full default run (4 maps): PASS in 6 min 20 s wall time. Host load average was 9.5 at the start and 39 at the end, because other replications run in parallel. The container saw nproc=3, and OMP_NUM_THREADS=3.
6. Checked a written segmentation PNG by eye (lab_ipa, Voronoi): the rooms are separated sensibly.

## Result

```
map                          algorithm        time[s]  segs  rec_mic  rec_mac prec_mic prec_mac
lab_ipa                      morphological       0.21     8    0.969    0.988    0.825    0.880
lab_ipa                      distance            0.25     9    0.936    0.958    0.862    0.935
lab_ipa                      voronoi             0.76    12    0.903    0.897    0.821    0.847
lab_ipa                      semantic           21.05    11    0.948    0.933    0.846    0.839
lab_ipa                      vrf                13.36    10    0.914    0.908    0.791    0.822
lab_a_scan                   morphological       0.43    29    0.990    0.815    0.667    0.738
lab_a_scan                   distance            0.47    29    0.992    0.889    0.791    0.841
lab_a_scan                   voronoi             1.74    55    0.980    0.670    0.846    0.867
lab_a_scan                   semantic           58.22    33    0.981    0.936    0.881    0.843
lab_a_scan                   vrf                31.97    38    0.984    0.749    0.874    0.893
office_e                     morphological       0.26    20    0.999    0.994    0.930    0.789
office_e                     distance            0.29    32    0.995    0.976    0.942    0.964
office_e                     voronoi             1.37    38    0.969    0.836    0.980    0.983
office_e                     semantic           49.33    56    0.543    0.620    0.819    0.628
office_e                     vrf               103.45    24    0.941    0.958    0.812    0.758
lab_ipa_furnitures           morphological       0.19     8    0.855    0.757    0.808    0.561
lab_ipa_furnitures           distance            0.24    12    0.744    0.656    0.835    0.824
lab_ipa_furnitures           voronoi             0.73    12    0.814    0.815    0.811    0.824
lab_ipa_furnitures           semantic           17.83     9    0.856    0.842    0.753    0.697
lab_ipa_furnitures           vrf                46.00    11    0.845    0.848    0.777    0.803

[demo] per-algorithm means over 4 maps (macro recall / macro precision / runtime):
[demo]   morphological  recall=0.889 precision=0.742 time=0.27s (4 runs)
[demo]   distance       recall=0.870 precision=0.891 time=0.31s (4 runs)
[demo]   voronoi        recall=0.805 precision=0.880 time=1.15s (4 runs)
[demo]   semantic       recall=0.833 precision=0.752 time=36.61s (4 runs)
[demo]   vrf            recall=0.866 precision=0.819 time=48.69s (4 runs)
[demo] failures: 0, outputs in /out
[demo] RESULT: PASS
```
Timings are from a heavily loaded host (load average 9 to 39, 3 CPUs for the container).

## How to reproduce

```bash
git clone -b osrr-replication https://github.com/OpenSourceRoboticsRepos/ipa320__ipa_coverage_planning.git
cd ipa320__ipa_coverage_planning
docker build --progress=plain -t osrr/ipa320__ipa_coverage_planning:demo .
docker run --rm --name osrr_ipaseg -e ROS_DOMAIN_ID=189 -v $PWD/out:/out osrr/ipa320__ipa_coverage_planning:demo
# subset/other maps: -e MAPS=lab_ipa,office_e,NLB_furnitures -e ALGOS=1,2,3,4,5
```
Outputs: `/out/*_segmented_<n><algo>.png`, `*_gt_color_segmentation.png`, `results.csv`, `server.log`. roscore listens on port 11300+ROS_DOMAIN_ID (11489).

## Limitations / notes

- This is a subset of the paper's benchmark (4 of 40 maps), and the numbers were not compared one-to-one with the paper's tables. The full benchmark can be run with `-e MAPS=<all 40 names>`, or with the upstream `room_segmentation_evaluation.launch`, but semantic and VRF take about 20 to 100 s per map on CPU here.
- PASS criterion (defined for this replication, not by the paper): all runs succeed, and each algorithm's mean macro recall and macro precision is at least 0.5.
- VRF results differ slightly between runs (lab_ipa gave 11 segments in a first test run and 10 in the final run), so inference is somewhat non-deterministic.
- Semantic/VRF use the bundled pre-trained classifiers. Retraining (AdaBoost/CRF) was not run.
- The coverage-planning packages (`ipa_room_exploration`, `ipa_building_navigation`, ICRA 2018 paper) were not built.
- Reviewer note (result changed from success to partial): the paper is a comparative survey whose main result is the per-algorithm recall/precision/runtime over the 40-map benchmark (with and without furniture). Here only 4 maps were run and the figures were not compared with the paper's tables, so the main claim (the relative performance of the five methods) was not checked. The code builds and all five segmentation methods run correctly with the bundled classifiers.
