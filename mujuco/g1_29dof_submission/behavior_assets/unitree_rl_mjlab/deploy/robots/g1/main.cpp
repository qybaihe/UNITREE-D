#include "FSM/CtrlFSM.h"
#include "FSM/State_Passive.h"
#include "FSM/State_FixStand.h"
#include "FSM/State_RLBase.h"
#include "State_Mimic.h"
#include "ContinuousDemo.h"
#include <cstdlib>
#include <unordered_map>

std::unique_ptr<LowCmd_t> FSMState::lowcmd = nullptr;
std::shared_ptr<LowState_t> FSMState::lowstate = nullptr;
std::shared_ptr<Keyboard> FSMState::keyboard = std::make_shared<Keyboard>();

void init_fsm_state()
{
    auto lowcmd_sub = std::make_shared<unitree::robot::g1::subscription::LowCmd>();
    usleep(0.2 * 1e6);
    if(!lowcmd_sub->isTimeout())
    {
        spdlog::critical("The other process is using the lowcmd channel, please close it first.");
        unitree::robot::go2::shutdown();
        // exit(0);
    }
    FSMState::lowcmd = std::make_unique<LowCmd_t>();
    FSMState::lowstate = std::make_shared<LowState_t>();
    spdlog::info("Waiting for connection to robot...");
    FSMState::lowstate->wait_for_connection();
    spdlog::info("Connected to robot.");
}

int main(int argc, char** argv)
{
    // Load parameters
    boost::program_options::variables_map vm;
    try {
        vm = param::helper(argc, argv);
    } catch(const std::exception& error) {
        std::cerr << "Argument error: " << error.what() << std::endl;
        return 2;
    }

    std::cout << " --- Unitree Robotics --- \n";
    std::cout << "     G1-29dof Controller \n";

    // Unitree DDS Config
    unitree::robot::ChannelFactory::Instance()->Init(param::domain_id, vm["network"].as<std::string>());

    init_fsm_state();

    FSMState::lowcmd->msg_.mode_machine() = 5; // 29dof
    if(!FSMState::lowcmd->check_mode_machine(FSMState::lowstate)) {
        spdlog::critical("Unmatched robot type.");
        exit(-1);
    }

    // Initialize FSM
    auto fsm = std::make_unique<CtrlFSM>(param::config["FSM"]);
    fsm->start();

    if(param::auto_state == "mission") {
        int result = 0;
        try {
            ContinuousDemo mission(*fsm);
            mission.run();
        } catch(const std::exception& error) {
            spdlog::error("[mission] ABORT: {}", error.what());
            param::set_velocity_command({0, 0, 0});
            fsm->request_state(1);
            usleep(100000);
            result = 5;
        }
        // The launcher owns the matching simulator and stops it immediately.
        spdlog::shutdown();
        std::cout.flush();
        std::cerr.flush();
        std::_Exit(result);
    }

    if(param::auto_state != "") {
        const std::unordered_map<std::string, int> auto_states {
            {"velocity", 3},
            {"dance", 5}
        };

        spdlog::info("Simulation automation enabled on DDS domain 1 / loopback only.");
        usleep(0.05 * 1e6);
        fsm->request_state(2); // FixStand
        sleep(3);              // FixStand interpolation is 2 seconds
        fsm->request_state(auto_states.at(param::auto_state));
        spdlog::info(
            "Automated state: {} (command: {:.2f}, {:.2f}, {:.2f})",
            param::auto_state,
            param::fixed_velocity_command[0],
            param::fixed_velocity_command[1],
            param::fixed_velocity_command[2]
        );

        if(param::auto_duration > 0.0) {
            usleep(static_cast<useconds_t>(param::auto_duration * 1e6));
            spdlog::info("Automated state duration complete; closing the simulation controller");
            // This one-shot path is guarded by --simulation-only. Avoid the
            // upstream DDS/global-thread teardown race; the launcher immediately
            // terminates the exact simulator PID it owns.
            spdlog::shutdown();
            std::cout.flush();
            std::cerr.flush();
            std::_Exit(0);
        }
    }

    std::cout << "Press [L2 + Up] to enter FixStand mode.\n";
    std::cout << "And then press [R2 + A] to start controlling the robot.\n";
    std::cout << "And then press [R1 + A/B/Y/X] to control the robot dance.\n";

    while (true)
    {
        sleep(1);
    }
    
    return 0;
}
