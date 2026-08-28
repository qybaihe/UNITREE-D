#pragma once

#include "FSMState.h"
#include <atomic>
#include <chrono>
#include <cmath>
#include <thread>

// Mission inference follows the simulator's tick, not the host wall clock.
// This keeps a 50-Hz policy in step when WSL adjusts its clock or rendering lags.
class PolicyClock
{
    using Clock = std::chrono::steady_clock;
public:
    explicit PolicyClock(double step_dt)
        : simulation_(param::auto_state == "mission"),
          period_ms_(static_cast<uint64_t>(std::llround(step_dt * 1000))),
          period_(std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(step_dt))),
          next_wall_(Clock::now())
    {
        if (simulation_) next_tick_ = simulator_tick();
    }

    bool wait(const std::atomic<bool>& running)
    {
        while (running.load()) {
            if (simulation_) {
                const uint64_t tick = simulator_tick();
                if (tick >= next_tick_) {
                    next_tick_ += period_ms_;
                    // Do not burst obsolete actions after a scheduling stall.
                    if (tick >= next_tick_) next_tick_ = tick + period_ms_;
                    return true;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            } else {
                std::this_thread::sleep_until(next_wall_);
                next_wall_ += period_;
                return running.load();
            }
        }
        return false;
    }

private:
    static uint64_t simulator_tick()
    {
        std::lock_guard<std::mutex> lock(FSMState::lowstate->mutex_);
        return FSMState::lowstate->msg_.tick();
    }
    const bool simulation_;
    const uint64_t period_ms_;
    const Clock::duration period_;
    Clock::time_point next_wall_;
    uint64_t next_tick_ = 0;
};
