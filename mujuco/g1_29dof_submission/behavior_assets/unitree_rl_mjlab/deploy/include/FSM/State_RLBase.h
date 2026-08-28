// Copyright (c) 2025, Unitree Robotics Co., Ltd.
// All rights reserved.

#pragma once

#include "FSMState.h"
#include "PolicyClock.h"
#include "isaaclab/envs/mdp/actions/joint_actions.h"
#include "isaaclab/envs/mdp/terminations.h"
#include <atomic>

class State_RLBase : public FSMState
{
public:
    State_RLBase(int state_mode, std::string state_string);
    
    void enter()
    {
        // set gain
        for (int i = 0; i < env->robot->data.joint_stiffness.size(); ++i)
        {
            lowcmd->msg_.motor_cmd()[i].kp() = env->robot->data.joint_stiffness[i];
            lowcmd->msg_.motor_cmd()[i].kd() = env->robot->data.joint_damping[i];
            lowcmd->msg_.motor_cmd()[i].dq() = 0;
            lowcmd->msg_.motor_cmd()[i].tau() = 0;
        }

        env->robot->update();
        // Hold the previous state's targets until the first complete policy output.
        action_snapshot_.resize(env->robot->data.joint_ids_map.size());
        for (size_t i = 0; i < action_snapshot_.size(); ++i) {
            action_snapshot_[i] = lowcmd->msg_.motor_cmd()[env->robot->data.joint_ids_map[i]].q();
        }
        // Start policy thread
        policy_thread_running = true;
        policy_thread = std::thread([this]{
            env->reset();
            PolicyClock policy_clock(env->step_dt);

            while (policy_clock.wait(policy_thread_running))
            {
                env->step();
                std::lock_guard<std::mutex> lock(action_mutex_);
                action_snapshot_ = env->action_manager->processed_actions();
            }
        });
    }

    void run();
    
    void exit()
    {
        policy_thread_running = false;
        if (policy_thread.joinable()) {
            policy_thread.join();
        }
    }

private:
    std::unique_ptr<isaaclab::ManagerBasedRLEnv> env;

    std::thread policy_thread;
    std::atomic<bool> policy_thread_running {false};
    std::mutex action_mutex_;
    std::vector<float> action_snapshot_;
};

REGISTER_FSM(State_RLBase)
