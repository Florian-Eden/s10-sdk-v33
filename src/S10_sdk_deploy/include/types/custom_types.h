#pragma once

#include "common_types.h"

namespace types{
    enum RobotName{
        S10 = 11,
    };

    enum RobotType{
        QuadrupedWheel = 1,
    };

    enum RobotMotionState{
        WaitingForStand = 0,
        StandingUp      = 1,
        JointDamping    = 2,
        LieDown         = 4,
        RLControlMode   = 6,
    };

    enum StateName{
        kInvalid      = -1,
        kIdle         = 0,
        kStandUp      = 1,
        kJointDamping = 2,
        kLieDown      = 4,
        kRLControl    = 6,
    };

    enum RemoteCommandType{
        kKeyBoard = 0,
        kGamepad,
        kDDS,
    };
    
    enum KeyCode {
        L1,
        L2,
        R1,
        R2,
        UNKNOWN
    };

    inline KeyCode gamepad_key(const std::string& name, bool accept_g20) {
        if (name == "G12_KEY_C") return KeyCode::L1;
        if (name == "G12_KEY_A") return KeyCode::L2;
        if (name == "G12_KEY_B") return KeyCode::R1;
        if (name == "G12_KEY_D") return KeyCode::R2;
        if (accept_g20) {
            if (name == "G20_KEY_L1") return KeyCode::L1;
            if (name == "G20_KEY_L2") return KeyCode::L2;
            if (name == "G20_KEY_R1") return KeyCode::R1;
            if (name == "G20_KEY_R2") return KeyCode::R2;
        }
        return KeyCode::UNKNOWN;
    }

    inline std::string GetAbsPath(){
        char buffer[PATH_MAX];
        if(getcwd(buffer, sizeof(buffer)) != NULL){
            return std::string(buffer);
        }
        return "";
    }
};
