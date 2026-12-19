// No ROS initialization. Execute the SDK's actual model with reproducible inputs.
#include <array>
#include <cmath>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include "s10_policy_runner.hpp"

int main(int argc, char** argv) {
    if (argc != 3) return 2;
    const bool tuned = std::string(argv[2]) == "changed";
    const std::array<float, 4> kp = tuned ? std::array<float, 4>{81, 82, 83, 0}
                                         : std::array<float, 4>{80, 80, 80, 0};
    const std::array<float, 4> kd = tuned ? std::array<float, 4>{2.1f, 2.2f, 2.3f, .9f}
                                         : std::array<float, 4>{2, 2, 2, .8f};
    auto runner = std::make_shared<S10PolicyRunner>("s10_policy",argv[1]);
    RobotBasicState state;
    UserCommand command{};
    runner->OnEnter();
    std::cout << std::setprecision(9) << "frame,joint,kp,pos,kd,vel,tau\n";
    for (int t = 0; t < 181; ++t) {
        if (t == 180) runner->OnEnter();
        const int n = t % 180;
        command.forward_vel_scale = .25f * std::sin(n * .03f);
        state.base_omega << .02f, -.01f, .04f;
        state.base_rot_mat = RpyToRm(Vec3f(.01f, -.02f, .03f));
        for (int i = 0; i < 16; ++i) {
            state.joint_vel(i) = .2f * std::cos((i + n) * .04f);
            state.joint_pos(i) = .1f * std::sin((i + n) * .04f);
        }
        MatXf m = runner->getRobotAction(state, command).ConvertToMat();
        if (m.rows() != 16 || m.cols() != 5 || !m.allFinite())
            throw std::runtime_error("bad action");
        for (int i = 0; i < 16; ++i) {
            double p = kp[i%4] * (n < 150 ? .2 + .8*n/150. : 1.);
            double d = kd[i%4] * (n < 150 ? 1.5 : 1.);
            if (std::abs(m(i,0) - p) > 2e-5 || std::abs(m(i,2) - d) > 1e-6)
                throw std::runtime_error("gain mismatch");
            std::cout << t << ',' << i;
            for (int c = 0; c < 5; ++c) std::cout << ',' << m(i,c);
            std::cout << '\n';
        }
    }
}
