// OSRR replication helper: headless subset of ipa_room_segmentation/ros/src/evaluation_numeric_properties.cpp
// (the ICRA 2016 "Room segmentation: survey, implementation, and analysis" benchmark).
// Sends selected test maps to the room_segmentation_server action server with each selected algorithm,
// using the same dynamic_reconfigure settings as the upstream evaluation node, and computes
// recall/precision against the bundled ground truth with the upstream EvaluationSegmentation class.
//
// Params (private): ~maps "lab_ipa,office_e,..."  ~algorithms "1,2,3,4,5"  ~out_dir "/out"
//                   ~min_recall 0.5  ~min_precision 0.5  (per-algorithm mean thresholds for PASS)
#include <ros/ros.h>
#include <ros/package.h>
#include <opencv2/opencv.hpp>
#include <cv_bridge/cv_bridge.h>
#include <actionlib/client/simple_action_client.h>
#include <ipa_building_msgs/MapSegmentationAction.h>
#include <sensor_msgs/image_encodings.h>
#include <ipa_room_segmentation/timer.h>
#include <ipa_room_segmentation/evaluation_segmentation.h>
#include <ipa_room_segmentation/dynamic_reconfigure_client.h>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

static std::vector<std::string> split(const std::string& s)
{
	std::vector<std::string> out;
	std::stringstream ss(s);
	std::string item;
	while (std::getline(ss, item, ','))
		if (!item.empty())
			out.push_back(item);
	return out;
}

static const char* algoName(int a)
{
	switch (a) { case 1: return "morphological"; case 2: return "distance"; case 3: return "voronoi";
	             case 4: return "semantic"; case 5: return "vrf"; default: return "?"; }
}

int main(int argc, char** argv)
{
	ros::init(argc, argv, "osrr_eval_subset");
	ros::NodeHandle n, pn("~");
	std::string maps_str, algos_str, out_dir;
	double min_recall, min_precision, timeout;
	pn.param<std::string>("maps", maps_str, "lab_ipa,lab_a_scan,office_e,lab_ipa_furnitures");
	pn.param<std::string>("algorithms", algos_str, "1,2,3,4,5");
	pn.param<std::string>("out_dir", out_dir, "/out");
	pn.param("min_recall", min_recall, 0.5);
	pn.param("min_precision", min_precision, 0.5);
	pn.param("timeout", timeout, 1800.0);
	const std::vector<std::string> maps = split(maps_str);
	std::vector<int> algos;
	for (const std::string& a : split(algos_str)) algos.push_back(std::atoi(a.c_str()));
	if (system(("mkdir -p " + out_dir).c_str()) != 0) ROS_WARN("could not create %s", out_dir.c_str());

	const double map_resolution = 0.05;
	const std::string test_maps = ros::package::getPath("ipa_room_segmentation") + "/common/files/test_maps/";
	actionlib::SimpleActionClient<ipa_building_msgs::MapSegmentationAction> ac("room_segmentation_server", true);
	ROS_INFO("Waiting for action server to start.");
	if (!ac.waitForServer(ros::Duration(120.0)))
	{
		std::printf("[demo] RESULT: FAIL (action server not available)\n");
		return 1;
	}

	std::vector<double> sum_rec(algos.size(), 0.), sum_prec(algos.size(), 0.), sum_t(algos.size(), 0.);
	std::vector<int> n_ok(algos.size(), 0);
	int failures = 0;
	std::ofstream csv((out_dir + "/results.csv").c_str());
	csv << "map,algorithm,runtime_s,segments,recall_micro,recall_macro,precision_micro,precision_macro\n";
	std::printf("%-28s %-14s %9s %5s %8s %8s %8s %8s\n", "map", "algorithm", "time[s]", "segs", "rec_mic", "rec_mac", "prec_mic", "prec_mac");

	for (const std::string& map_name : maps)
	{
		cv::Mat map = cv::imread(test_maps + map_name + ".png", 0);
		if (map.empty()) { ROS_ERROR("cannot read map %s", map_name.c_str()); ++failures; continue; }
		for (int y = 0; y < map.rows; y++)
			for (int x = 0; x < map.cols; x++)
				map.at<unsigned char>(y, x) = (map.at<unsigned char>(y, x) >= 250) ? 255 : 0;
		std::string map_name_basic = map_name;
		const size_t pos = map_name.find("_furnitures");
		if (pos != std::string::npos) map_name_basic = map_name.substr(0, pos);
		cv::Mat gt_map = cv::imread(test_maps + map_name_basic + "_gt_segmentation.png", CV_8U);

		for (size_t ai = 0; ai < algos.size(); ++ai)
		{
			const int algo = algos[ai];
			// same parameterization as the upstream evaluation node (evaluation_numeric_properties.cpp)
			DynamicReconfigureClient drc(n, "room_segmentation_server/set_parameters", "room_segmentation_server/parameter_updates");
			drc.setConfig("room_segmentation_algorithm", algo);
			if (algo == 1) { drc.setConfig("room_area_factor_lower_limit_morphological", 0.8); drc.setConfig("room_area_factor_upper_limit_morphological", 47.0); }
			if (algo == 2) { drc.setConfig("room_area_factor_lower_limit_distance", 0.35); drc.setConfig("room_area_factor_upper_limit_distance", 163.0); }
			if (algo == 3)
			{
				drc.setConfig("room_area_factor_lower_limit_voronoi", 0.1); drc.setConfig("room_area_factor_upper_limit_voronoi", 1000000.);
				drc.setConfig("voronoi_neighborhood_index", 280); drc.setConfig("max_iterations", 150);
				drc.setConfig("min_critical_point_distance_factor", 0.5); drc.setConfig("max_area_for_merging", 12.5);
			}
			if (algo == 4) { drc.setConfig("room_area_factor_lower_limit_semantic", 1.0); drc.setConfig("room_area_factor_upper_limit_semantic", 1000000.); }
			if (algo == 5)
			{
				drc.setConfig("room_area_lower_limit_voronoi_random", 1.53); drc.setConfig("room_area_upper_limit_voronoi_random", 1000000.);
				drc.setConfig("max_iterations", 150); drc.setConfig("voronoi_random_field_epsilon_for_neighborhood", 7);
				drc.setConfig("min_neighborhood_size", 5); drc.setConfig("min_voronoi_random_field_node_distance", 7.0);
				drc.setConfig("max_voronoi_random_field_inference_iterations", 9000); drc.setConfig("max_area_for_merging", 12.5);
			}

			sensor_msgs::Image img;
			cv_bridge::CvImage cv_image;
			cv_image.encoding = "mono8";
			cv_image.image = map;
			cv_image.toImageMsg(img);
			ipa_building_msgs::MapSegmentationGoal goal;
			goal.input_map = img;
			goal.map_resolution = map_resolution;
			goal.return_format_in_meter = false;
			goal.return_format_in_pixel = true;
			goal.robot_radius = 0.3;
			Timer tim;
			ac.sendGoal(goal);
			if (!ac.waitForResult(ros::Duration(timeout)) || ac.getState() != actionlib::SimpleClientGoalState::SUCCEEDED)
			{
				ROS_ERROR("segmentation of %s with %s failed or timed out", map_name.c_str(), algoName(algo));
				ac.cancelGoal();
				++failures;
				continue;
			}
			const double runtime = tim.getElapsedTimeInSec();
			ipa_building_msgs::MapSegmentationResultConstPtr result = ac.getResult();
			cv::Mat segmented_map = cv_bridge::toCvCopy(result->segmented_map, sensor_msgs::image_encodings::TYPE_32SC1)->image;
			const int segments = (int)result->room_information_in_pixel.size();

			// colored output image
			cv::Mat color;
			segmented_map.convertTo(color, CV_8U);
			cv::cvtColor(color, color, cv::COLOR_GRAY2BGR);
			srand(1);
			for (int i = 1; i <= segments; ++i)
			{
				const cv::Vec3b c((rand() % 250) + 1, (rand() % 250) + 1, (rand() % 250) + 1);
				for (int v = 0; v < segmented_map.rows; ++v)
					for (int u = 0; u < segmented_map.cols; ++u)
						if (segmented_map.at<int>(v, u) == i) color.at<cv::Vec3b>(v, u) = c;
			}
			cv::imwrite(out_dir + "/" + map_name + "_segmented_" + std::to_string(algo) + algoName(algo) + ".png", color);

			double prec_mic = 0, prec_mac = 0, rec_mic = 0, rec_mac = 0;
			cv::Mat gt_color;
			EvaluationSegmentation es;
			es.computePrecisionRecall(gt_map, gt_color, segmented_map, prec_mic, prec_mac, rec_mic, rec_mac, true);
			cv::imwrite(out_dir + "/" + map_name + "_gt_color_segmentation.png", gt_color);

			std::printf("%-28s %-14s %9.2f %5d %8.3f %8.3f %8.3f %8.3f\n", map_name.c_str(), algoName(algo), runtime, segments,
					rec_mic, rec_mac, prec_mic, prec_mac);
			std::fflush(stdout);
			csv << map_name << "," << algoName(algo) << "," << runtime << "," << segments << "," << rec_mic << "," << rec_mac << ","
					<< prec_mic << "," << prec_mac << "\n";
			csv.flush();
			if (segments < 1) ++failures;
			sum_rec[ai] += rec_mac; sum_prec[ai] += prec_mac; sum_t[ai] += runtime; n_ok[ai]++;
		}
	}

	bool pass = (failures == 0);
	std::printf("\n[demo] per-algorithm means over %zu maps (macro recall / macro precision / runtime):\n", maps.size());
	for (size_t ai = 0; ai < algos.size(); ++ai)
	{
		const int k = std::max(1, n_ok[ai]);
		const double r = sum_rec[ai] / k, p = sum_prec[ai] / k;
		std::printf("[demo]   %-14s recall=%.3f precision=%.3f time=%.2fs (%d runs)\n", algoName(algos[ai]), r, p, sum_t[ai] / k, n_ok[ai]);
		if (n_ok[ai] == 0 || r < min_recall || p < min_precision) pass = false;
	}
	std::printf("[demo] failures: %d, outputs in %s\n", failures, out_dir.c_str());
	std::printf("[demo] RESULT: %s\n", pass ? "PASS" : "FAIL");
	return pass ? 0 : 1;
}
