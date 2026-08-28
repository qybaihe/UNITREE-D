#pragma once

#include "FSM/CtrlFSM.h"
#include "FSM/FSMState.h"
#include <unitree/robot/channel/channel_subscriber.hpp>
#include <unitree/idl/go2/SportModeState_.hpp>
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <fstream>
#include <mutex>
#include <stdexcept>
#include <thread>

// A simulation-only supervisor. It changes velocity commands and FSM states,
// never MuJoCo qpos/qvel, model geometry, policy weights, or external forces.
// Course coordinates must match scene_29dof_mission.xml (forward = world +X).
class ContinuousDemo
{
    using Clock = std::chrono::steady_clock;
    using SportState = unitree_go::msg::dds_::SportModeState_;

    struct Snapshot
    {
        double t = 0;
        float x = 0, y = 0, z = 0;
        float vx = 0, vy = 0;
        float roll = 0, pitch = 0, yaw = 0;
    };

public:
    explicit ContinuousDemo(CtrlFSM& fsm) : fsm_(fsm)
    {
        if (!param::simulation_only || param::domain_id != 1) {
            throw std::runtime_error("ContinuousDemo is restricted to the loopback simulator");
        }
        position_sub_ = std::make_unique<unitree::robot::ChannelSubscriber<SportState>>("rt/sportmodestate");
        position_sub_->InitChannel([this](const void* data) {
            const auto& msg = *static_cast<const SportState*>(data);
            std::lock_guard<std::mutex> lock(position_mutex_);
            position_ = msg.position();
            velocity_ = msg.velocity();
            position_received_ = Clock::now();
        });
    }

    void run()
    {
        param::set_velocity_command({0, 0, 0});
        const auto deadline = Clock::now() + std::chrono::seconds(5);
        while (!position_ready()) {
            if (Clock::now() > deadline) {
                throw std::runtime_error("No simulator position feedback on rt/sportmodestate");
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        auto s = sample();
        if (s.t > 5.5 || std::abs(s.x) > 0.4 || std::abs(s.y) > 0.4) {
            throw std::runtime_error("Mission requires a freshly started mission scene at the origin");
        }

        switch_state(2);
        set_phase("PREPARE", sample());
        wait_seconds(3.0, 2);
        switch_state(3);
        // The standard simulator releases its starting support at t=10.2 s.
        // No forward travel is requested before t=11.5 s.
        set_phase("LOAD_TRANSFER", sample());
        while ((s = sample()).t < 11.5) {
            require_state(3);
            tick();
        }

        traverse("WALK_IN", 1.45f, 0.35f, 14.0);
        traverse("OBSTACLE", 3.10f, 0.55f, 10.0);
        traverse("WALK_OUT", 4.00f, 0.35f, 10.0);

        set_phase("SETTLE", sample());
        const double settle_start = sample().t;
        double quiet_since = -1;
        while (true) {
            s = sample();
            require_state(3);
            command_path(0.0f, s);
            const bool quiet = std::hypot(s.vx, s.vy) < 0.18f &&
                std::abs(s.roll) < 0.22f && std::abs(s.pitch) < 0.22f && command_x_ < 0.02f;
            if (quiet && quiet_since < 0) quiet_since = s.t;
            if (!quiet) quiet_since = -1;
            if (quiet_since >= 0 && s.t - quiet_since >= 1.0) break;
            if (s.t - settle_start > 8.0) {
                throw std::runtime_error("Robot did not settle safely before the dance");
            }
            tick();
        }

        param::set_velocity_command({0, 0, 0});
        // The upstream mimic state aligns reference yaw with the current robot.
        // Its policy has no absolute XY observation; no teleport/reset is used.
        switch_state(5);
        set_phase("DANCE", sample());
        wait_seconds(param::auto_duration > 0 ? param::auto_duration : 12.0, 5);

        switch_state(3);
        set_phase("FINISH_BALANCE", sample());
        wait_seconds(3.0, 3);
        set_phase("COMPLETE", sample());
        spdlog::info("[mission] SUCCESS: walk -> step traversal -> walk -> official dance; one continuous simulation");
        if (param::hold_after_mission) {
            spdlog::info("[mission] Holding balance. Close the MuJoCo window or press Ctrl+C to stop.");
            while (true) {
                sample();
                require_state(3);
                tick();
            }
        }
    }

private:
    bool position_ready()
    {
        std::lock_guard<std::mutex> lock(position_mutex_);
        return position_received_.time_since_epoch().count() != 0;
    }

    Snapshot sample()
    {
        Snapshot s;
        {
            std::lock_guard<std::mutex> lock(position_mutex_);
            if (Clock::now() - position_received_ > std::chrono::seconds(1)) {
                throw std::runtime_error("Simulator position feedback is stale");
            }
            s.x = position_[0]; s.y = position_[1]; s.z = position_[2];
            s.vx = velocity_[0]; s.vy = velocity_[1];
        }
        {
            std::lock_guard<std::mutex> lock(FSMState::lowstate->mutex_);
            const auto& msg = FSMState::lowstate->msg_;
            s.t = msg.tick() * 0.001;
            s.roll = msg.imu_state().rpy()[0];
            s.pitch = msg.imu_state().rpy()[1];
            s.yaw = msg.imu_state().rpy()[2];
        }
        for (double value : {s.t, double(s.x), double(s.y), double(s.z), double(s.vx),
                             double(s.vy), double(s.roll), double(s.pitch), double(s.yaw)}) {
            if (!std::isfinite(value)) throw std::runtime_error("Non-finite simulator state");
        }
        if (s.t + 0.01 < last_sim_time_) {
            throw std::runtime_error("Simulation was reset during the mission; aborting without replay");
        }
        if (s.t > last_sim_time_) sim_progress_time_ = Clock::now();
        if (Clock::now() - sim_progress_time_ > std::chrono::seconds(5)) {
            throw std::runtime_error("Simulation clock stopped for more than five seconds");
        }
        last_sim_time_ = s.t;
        if (s.t > 11.5 && (s.z < 0.48 || std::abs(s.roll) > 0.8 || std::abs(s.pitch) > 0.8)) {
            throw std::runtime_error("Robot lost balance; stopping instead of continuing the sequence");
        }
        return s;
    }

    void switch_state(int state)
    {
        fsm_.request_state(state);
        const auto deadline = Clock::now() + std::chrono::seconds(2);
        while (fsm_.current_state_id() != state) {
            sample();
            if (Clock::now() > deadline) throw std::runtime_error("FSM transition timed out");
            tick();
        }
    }

    void require_state(int expected)
    {
        if (fsm_.current_state_id() != expected) {
            throw std::runtime_error("FSM exited the expected mission state (safety or manual transition)");
        }
    }

    void set_phase(const char* phase, const Snapshot& s)
    {
        spdlog::info("[mission] phase={} sim_t={:.3f} x={:.3f} y={:.3f} z={:.3f} vx={:.3f} vy={:.3f}",
                     phase, s.t, s.x, s.y, s.z, s.vx, s.vy);
        if (!param::mission_status_file.empty()) {
            const auto temporary = param::mission_status_file.string() + ".tmp";
            std::ofstream status(temporary);
            status << phase << '\n';
            status.close();
            if (!status) throw std::runtime_error("Cannot write the mission display status");
            std::filesystem::rename(temporary, param::mission_status_file);
        }
    }

    void wait_seconds(double duration, int state)
    {
        const double start = sample().t;
        while (sample().t - start < duration) {
            require_state(state);
            tick();
        }
    }

    void traverse(const char* phase, float target_x, float speed, double timeout)
    {
        auto s = sample();
        set_phase(phase, s);
        const double start = s.t;
        while (s.x < target_x) {
            require_state(3);
            if (std::abs(s.y) > 0.80f || std::abs(s.yaw) > 0.65f) {
                throw std::runtime_error("Robot left the safe obstacle lane");
            }
            if (s.t - start > timeout) throw std::runtime_error("Timed out reaching a course waypoint");
            command_path(speed, s);
            tick();
            s = sample();
        }
    }

    void command_path(float speed, const Snapshot& s)
    {
        const float dt = std::clamp(float(s.t - command_time_), 0.0f, 0.05f);
        command_time_ = s.t;
        command_x_ += std::clamp(speed - command_x_, -0.50f * dt, 0.50f * dt);
        // Lightweight course following, still using the unchanged official policy.
        const float world_y = std::clamp(-0.65f * s.y, -0.15f, 0.15f);
        const float c = std::cos(s.yaw), sn = std::sin(s.yaw);
        param::set_velocity_command({c * command_x_ + sn * world_y,
            -sn * command_x_ + c * world_y, std::clamp(-1.2f * s.yaw, -0.30f, 0.30f)});
    }

    static void tick() { std::this_thread::sleep_for(std::chrono::milliseconds(20)); }

    CtrlFSM& fsm_;
    std::mutex position_mutex_;
    std::array<float, 3> position_ {}, velocity_ {};
    Clock::time_point position_received_ {};
    Clock::time_point sim_progress_time_ = Clock::now();
    double last_sim_time_ = 0, command_time_ = 0;
    float command_x_ = 0;
    // Destroy the subscriber before its callback's storage/mutex.
    std::unique_ptr<unitree::robot::ChannelSubscriber<SportState>> position_sub_;
};
