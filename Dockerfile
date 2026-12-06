# OSRR replication of ipa320/ipa_coverage_planning (ICRA 2016: "Room segmentation: Survey, implementation, and analysis")
# Builds ipa_building_msgs + ipa_room_segmentation (ROS 1 Noetic, branch noetic_dev) and a small headless
# evaluation client (docker/osrr_room_seg_demo) that runs the paper's 5 segmentation algorithms
# (morphological, distance, Voronoi, semantic/AdaBoost, Voronoi random field) on bundled test maps
# and scores them against the bundled ground truth with the upstream EvaluationSegmentation code.
#
# Build:  docker build --progress=plain -t osrr/ipa320__ipa_coverage_planning:demo .
# Run:    docker run --rm --name osrr_ipaseg -e ROS_DOMAIN_ID=189 osrr/ipa320__ipa_coverage_planning:demo
#         (optional: -e MAPS=lab_ipa,office_e -e ALGOS=1,2,3 -v $PWD/out:/out to keep the segmented PNGs/CSV)
# CPU only. Prints "[demo] RESULT: PASS|FAIL".
FROM ros:noetic-ros-base-focal

ARG MAKE_JOBS=3
RUN apt-get update && apt-get install -y --no-install-recommends \
        build-essential python3-catkin-tools \
        ros-noetic-cv-bridge ros-noetic-dynamic-reconfigure ros-noetic-actionlib \
        ros-noetic-libdlib ros-noetic-opengm libopencv-dev libboost-all-dev \
    && rm -rf /var/lib/apt/lists/*

COPY . /ws/src/ipa_coverage_planning
# demo package lives next to the upstream sources (it compiles common/src/evaluation_segmentation.cpp from there)
RUN mv /ws/src/ipa_coverage_planning/docker/osrr_room_seg_demo /ws/src/osrr_room_seg_demo \
    && touch /ws/src/ipa_coverage_planning/docker/CATKIN_IGNORE

WORKDIR /ws
RUN . /opt/ros/noetic/setup.sh && \
    catkin_make -j${MAKE_JOBS} -DCMAKE_BUILD_TYPE=Release \
      -DCATKIN_WHITELIST_PACKAGES="ipa_building_msgs;ipa_room_segmentation;osrr_room_seg_demo"

COPY docker/run_demo.sh /run_demo.sh
ENV OMP_NUM_THREADS=3
CMD ["/run_demo.sh"]
