// Copyright (c) 2025, Unitree Robotics Co., Ltd.
// All rights reserved.

#pragma once

#include <stdint.h>
#include <chrono>
#include <iostream>
#include <boost/program_options.hpp>
#include <yaml-cpp/yaml.h>
#include <filesystem>
#include <spdlog/spdlog.h>
#include <spdlog/sinks/stdout_color_sinks.h>
#include <spdlog/sinks/basic_file_sink.h>
#include <spdlog/sinks/rotating_file_sink.h>
#include <memory>
#include <iomanip>
#include <array>
#include <cmath>
#include <mutex>

/* ---------- logger ---------- */
namespace spdlog
{
inline void create_logger(std::string log_path)
{
    auto console_sink = std::make_shared<spdlog::sinks::stdout_color_sink_mt>();
    auto rotating_sink = std::make_shared<spdlog::sinks::rotating_file_sink_mt>(log_path, 5 * 1024 * 1024, 5);

    std::vector<spdlog::sink_ptr> sinks {console_sink, rotating_sink};
    auto logger = std::make_shared<spdlog::logger>("unitree", sinks.begin(), sinks.end());

    logger->set_pattern("[%Y-%m-%d %H:%M:%S] [%^%l%$] %v");
    logger->flush_on(spdlog::level::info);

    spdlog::set_default_logger(logger);
}

} // namespace spdlog


namespace param
{
inline std::string VERSION = "1.0.0.1";
inline std::filesystem::path bin_path;
inline std::filesystem::path proj_dir;
inline std::filesystem::path config_dir;
inline YAML::Node config;
inline int domain_id = 1;
inline bool simulation_only = false;
inline std::string auto_state;
inline std::array<float, 3> fixed_velocity_command {0.0f, 0.0f, 0.0f};
inline std::mutex fixed_velocity_mutex;
inline bool use_fixed_velocity_command = false;
inline double auto_duration = 0.0;
inline bool hold_after_mission = false;
inline std::filesystem::path mission_status_file;

inline std::array<float, 3> get_velocity_command()
{
    std::lock_guard<std::mutex> lock(fixed_velocity_mutex);
    return fixed_velocity_command;
}

inline void set_velocity_command(const std::array<float, 3>& command)
{
    std::lock_guard<std::mutex> lock(fixed_velocity_mutex);
    fixed_velocity_command = command;
}

inline std::filesystem::path get_bin_path() {
    std::vector<char> path(1024);
    ssize_t len = readlink("/proc/self/exe", &path[0], path.size());
    if (len != -1) {
        path[len] = '\0';  // Null-terminate the result
        return std::filesystem::path(&path[0]);
    } else {
        spdlog::error("Failed to get executable path.");
        exit(1);
    }
}

/* ---------- config.yaml ---------- */
inline void load_config_file()
{
    assert(std::filesystem::exists(bin_path)); // run param::helper before this function
    if(bin_path.parent_path().filename() == "bin" || bin_path.parent_path().filename() == "build")
    {
        proj_dir = bin_path.parent_path().parent_path();
        config_dir = proj_dir / "config";
    }
    else
    {
        proj_dir = bin_path.parent_path();
        config_dir = proj_dir;
    }

    try {
        std::string config_file = (config_dir / "config.yaml").string();
        if(std::filesystem::exists(config_file))
        {
            config = YAML::LoadFile(config_file);
        }
    } catch (const YAML::BadFile& e) {
        spdlog::error("Failed to load config.yaml: {}", e.what());
        exit(1);
    }
}

inline std::filesystem::path parser_policy_dir(std::filesystem::path policy_dir)
{
    // Load Policy
    if (policy_dir.is_relative()) {
        policy_dir = param::proj_dir / policy_dir;
    }

    // If there is no `exported` folder in this folder,
    // then sort all the folders under this folder and take the last folder
    if (!std::filesystem::exists(policy_dir / "exported")) {
        auto dirs = std::filesystem::directory_iterator(policy_dir);
        std::vector<std::filesystem::path> dir_list;
        for (const auto& entry : dirs) {
            if (entry.is_directory()) {
                dir_list.push_back(entry.path());
            }
        }
        if (!dir_list.empty()) {
            std::sort(dir_list.begin(), dir_list.end());
            // Check if there is an `exported` folder starting from the last folder
            for (auto it = dir_list.rbegin(); it != dir_list.rend(); ++it) {
                if (std::filesystem::exists(*it / "exported")) {
                    policy_dir = *it;
                    break;
                }
            }
        }
    }
    spdlog::info("Policy directory: {}", policy_dir.string());
    return policy_dir;
}

/* ---------- Command Line Parameters ---------- */
namespace po = boost::program_options;

//※ This function must be called at the beginning of main() function
inline po::variables_map helper(int argc, char** argv) 
{
    bin_path = get_bin_path();
    load_config_file();

    po::options_description desc("Unitree Controller");
    desc.add_options()
        ("help,h", "produce help message")
        ("version,v", "show version")
        ("log", "record log file")
        ("network,n", po::value<std::string>()->default_value("lo"), "dds network interface")
        ("domain-id", po::value<int>()->default_value(1), "DDS domain id")
        ("simulation-only", po::bool_switch()->default_value(false), "require loopback-only DDS for automated playback")
        ("auto-state", po::value<std::string>()->default_value(""), "automated state: velocity, dance, or mission")
        ("cmd-x", po::value<float>()->default_value(0.0f), "fixed forward velocity command in m/s")
        ("cmd-y", po::value<float>()->default_value(0.0f), "fixed lateral velocity command in m/s")
        ("cmd-yaw", po::value<float>()->default_value(0.0f), "fixed yaw-rate command in rad/s")
        ("duration", po::value<double>()->default_value(0.0), "automated state duration in seconds; 0 runs until interrupted")
        ("hold-after", po::bool_switch()->default_value(false), "mission only: keep balancing after the dance until the simulator closes")
        ("mission-status-file", po::value<std::filesystem::path>(), "optional mission phase file for the simulator display")
        ;

    po::variables_map vm;
    po::store(po::parse_command_line(argc, argv, desc), vm);
    po::notify(vm);

    domain_id = vm["domain-id"].as<int>();
    simulation_only = vm["simulation-only"].as<bool>();
    auto_state = vm["auto-state"].as<std::string>();
    fixed_velocity_command = {
        vm["cmd-x"].as<float>(),
        vm["cmd-y"].as<float>(),
        vm["cmd-yaw"].as<float>()
    };
    auto_duration = vm["duration"].as<double>();
    hold_after_mission = vm["hold-after"].as<bool>();
    if (vm.count("mission-status-file")) mission_status_file = vm["mission-status-file"].as<std::filesystem::path>();
    use_fixed_velocity_command = auto_state == "velocity" || auto_state == "mission";

    if(domain_id < 0 || domain_id > 232) {
        throw po::validation_error(po::validation_error::invalid_option_value, "domain-id");
    }
    if(auto_duration < 0.0 || !std::isfinite(auto_duration)) {
        throw po::validation_error(po::validation_error::invalid_option_value, "duration");
    }
    for(float value : fixed_velocity_command) {
        if(!std::isfinite(value)) {
            throw po::validation_error(po::validation_error::invalid_option_value, "velocity command");
        }
    }
    if(auto_state != "" && auto_state != "velocity" && auto_state != "dance" && auto_state != "mission") {
        throw po::validation_error(po::validation_error::invalid_option_value, "auto-state");
    }
    if(auto_state != "" && !simulation_only) {
        throw po::error("--auto-state requires --simulation-only");
    }
    if(simulation_only && (vm["network"].as<std::string>() != "lo" || domain_id != 1)) {
        throw po::error("--simulation-only requires --network lo --domain-id 1");
    }
    if(hold_after_mission && auto_state != "mission") {
        throw po::error("--hold-after is only valid for --auto-state mission");
    }
    if(!mission_status_file.empty() && auto_state != "mission") {
        throw po::error("--mission-status-file is only valid for --auto-state mission");
    }
    if(auto_state == "mission" && auto_duration > 30.0) {
        throw po::error("mission dance duration must be at most 30 seconds (0 selects 12 seconds)");
    }

    if (vm.count("help"))
    {
        std::cout << desc << std::endl;
        exit(0);
    }
    if (vm.count("version"))
    {
        std::cout << "Version: " << VERSION << std::endl;
        exit(0);
    }

#ifndef NDEBUG
    spdlog::set_level(spdlog::level::debug);
#else
    spdlog::set_level(spdlog::level::info);
#endif
    if(vm.count("log"))
    {
        std::filesystem::create_directories(proj_dir / "log");
        spdlog::create_logger(proj_dir.string() + "/log/log.txt");
    }

    return vm;
}

}
