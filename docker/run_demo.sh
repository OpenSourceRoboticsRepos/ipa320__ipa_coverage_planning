#!/bin/bash
# OSRR headless demo: room_segmentation_server (ROS 1 action server) + eval_subset client
# Env: MAPS (comma list of test map names), ALGOS (comma list 1..5), OUT_DIR, ROS_DOMAIN_ID (-> master port 11300+ID)
set -u
source /opt/ros/noetic/setup.bash
source /ws/devel/setup.bash
MAPS=${MAPS:-lab_ipa,lab_a_scan,office_e,lab_ipa_furnitures}
ALGOS=${ALGOS:-1,2,3,4,5}
OUT_DIR=${OUT_DIR:-/out}
PORT=$((11300 + ${ROS_DOMAIN_ID:-0}))
export ROS_MASTER_URI=http://localhost:${PORT}
export ROS_HOSTNAME=localhost
mkdir -p "$OUT_DIR"
echo "[demo] roscore on port ${PORT}; maps=${MAPS}; algorithms=${ALGOS}; nproc=$(nproc)"
roscore -p ${PORT} > /tmp/roscore.log 2>&1 &
for i in $(seq 1 30); do rostopic list >/dev/null 2>&1 && break; sleep 1; done
roslaunch -p ${PORT} ipa_room_segmentation room_segmentation_action_server.launch > "$OUT_DIR/server.log" 2>&1 &
# the server runs in namespace "room_segmentation" (as in upstream launch files)
ROS_NAMESPACE=room_segmentation rosrun osrr_room_seg_demo eval_subset _maps:="${MAPS}" _algorithms:="${ALGOS}" _out_dir:="${OUT_DIR}"
rc=$?
kill %2 2>/dev/null; sleep 2; kill %1 2>/dev/null; wait 2>/dev/null
exit $rc
