#pragma once

#include <iostream>
#include <boost/program_options.hpp>
#include <yaml-cpp/yaml.h>
#include <filesystem>
#include <stdexcept>
#include <cmath>

namespace param
{

constexpr int IDL_AUTO = -1;
constexpr int IDL_GO = 0;
constexpr int IDL_HG = 1;
constexpr int IDL_GO_MOTOR_LIMIT = 20;
constexpr int IDL_HG_MOTOR_LIMIT = 35;

inline int ResolveIdlType(const std::string &robot, int actuator_count, int configured_idl_type)
{
    if (configured_idl_type != IDL_AUTO &&
        configured_idl_type != IDL_GO &&
        configured_idl_type != IDL_HG)
    {
        throw std::invalid_argument("idl_type must be -1 (auto), 0 (unitree_go), or 1 (unitree_hg)");
    }

    int idl_type = configured_idl_type;
    if (idl_type == IDL_AUTO)
    {
        idl_type = robot == "as2" || actuator_count > IDL_GO_MOTOR_LIMIT ? IDL_HG : IDL_GO;
    }

    const int motor_limit = idl_type == IDL_GO ? IDL_GO_MOTOR_LIMIT : IDL_HG_MOTOR_LIMIT;
    if (actuator_count > motor_limit)
    {
        throw std::invalid_argument(
            std::string(idl_type == IDL_GO ? "unitree_go" : "unitree_hg") +
            " IDL supports at most " + std::to_string(motor_limit) +
            " actuators, but the model has " + std::to_string(actuator_count));
    }

    return idl_type;
}

inline struct SimulationConfig
{
    std::string robot;
    std::filesystem::path robot_scene;

    int domain_id;
    std::string interface;
    int idl_type = IDL_AUTO;

    int use_joystick;
    std::string joystick_type;
    std::string joystick_device;
    int joystick_bits;

    int print_scene_information;

    int enable_elastic_band;
    int band_attached_link = 0;
    double band_length = 0.0;
    double band_target_length = -1.0;
    double band_ramp_start = 0.0;
    double band_ramp_duration = 0.0;
    double auto_release_band_after = 0.0;
    double telemetry_interval = 0.0;
    std::filesystem::path mission_status_file;
    double snapshot_time = 0.0;

    void load_from_yaml(const std::string &filename)
    {
        auto cfg = YAML::LoadFile(filename);
        try
        {
            robot = cfg["robot"].as<std::string>();
            robot_scene = cfg["robot_scene"].as<std::string>();
            domain_id = cfg["domain_id"].as<int>();
            interface = cfg["interface"].as<std::string>();
            if (cfg["idl_type"])
            {
                idl_type = cfg["idl_type"].as<int>();
            }
            use_joystick = cfg["use_joystick"].as<int>();
            joystick_type = cfg["joystick_type"].as<std::string>();
            joystick_device = cfg["joystick_device"].as<std::string>();
            joystick_bits = cfg["joystick_bits"].as<int>();
            print_scene_information = cfg["print_scene_information"].as<int>();
            enable_elastic_band = cfg["enable_elastic_band"].as<int>();
        }
        catch(const std::exception& e)
        {
            std::cerr << e.what() << '\n';
            exit(EXIT_FAILURE);
        }
    }
} config;

/* ---------- Command Line Parameters ---------- */
namespace po = boost::program_options;

//※ This function must be called at the beginning of main() function
inline po::variables_map helper(int argc, char** argv)
{
    po::options_description desc("Unitree Mujoco");
    desc.add_options()
        ("help,h", "Show help message")
        ("domain_id,i", po::value<int>(&config.domain_id), "DDS domain ID; -i 0")
        ("network,n", po::value<std::string>(&config.interface), "DDS network interface; -n eth0")
        ("robot,r", po::value<std::string>(&config.robot), "Robot type; -r go2")
        ("scene,s", po::value<std::filesystem::path>(&config.robot_scene), "Robot scene file; -s scene_terrain.xml")
        ("idl_type,t", po::value<int>(&config.idl_type), "DDS IDL type: -1 auto, 0 unitree_go, 1 unitree_hg")
        ("elastic_band,e", po::value<int>(&config.enable_elastic_band), "Elastic band: 0 disabled, 1 enabled")
        ("band_length", po::value<double>(&config.band_length), "Elastic band rest length in meters")
        ("band_target_length", po::value<double>(&config.band_target_length), "Final band rest length for gradual load transfer; -1 disables ramp")
        ("band_ramp_start", po::value<double>(&config.band_ramp_start), "Simulation time to begin the band-length ramp")
        ("band_ramp_duration", po::value<double>(&config.band_ramp_duration), "Band-length ramp duration in simulation seconds")
        ("auto_release_band", po::value<double>(&config.auto_release_band_after), "Disable the elastic band after N simulation seconds")
        ("telemetry_interval", po::value<double>(&config.telemetry_interval), "Print base pose/velocity every N simulation seconds")
        ("mission_status_file", po::value<std::filesystem::path>(&config.mission_status_file), "Read mission display phase from a local status file (visual only)")
        ("snapshot_time", po::value<double>(&config.snapshot_time), "Save screenshot.png once after this simulation time; 0 disables")
    ;

    po::variables_map vm;
    po::store(po::parse_command_line(argc, argv, desc), vm);
    po::notify(vm);

    if (config.enable_elastic_band != 0 && config.enable_elastic_band != 1)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "elastic_band");
    }
    if (!std::isfinite(config.band_length) || config.band_length < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "band_length");
    }
    if (!std::isfinite(config.band_target_length) || config.band_target_length < -1.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "band_target_length");
    }
    if (!std::isfinite(config.band_ramp_start) || config.band_ramp_start < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "band_ramp_start");
    }
    if (!std::isfinite(config.band_ramp_duration) || config.band_ramp_duration < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "band_ramp_duration");
    }
    if (config.band_target_length >= 0.0 &&
        config.auto_release_band_after > 0.0 &&
        config.auto_release_band_after < config.band_ramp_start + config.band_ramp_duration)
    {
        throw po::error("--auto_release_band must not precede the end of the band ramp");
    }
    if (!std::isfinite(config.auto_release_band_after) || config.auto_release_band_after < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "auto_release_band");
    }
    if (!std::isfinite(config.telemetry_interval) || config.telemetry_interval < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "telemetry_interval");
    }
    if (!std::isfinite(config.snapshot_time) || config.snapshot_time < 0.0)
    {
        throw po::validation_error(po::validation_error::invalid_option_value, "snapshot_time");
    }
    
    if (vm.count("help"))
    {
        std::cout << desc << std::endl;
        exit(0);
    }

    return vm;
}

}
