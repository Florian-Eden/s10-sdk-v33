#include "basic_function.hpp"
#include "safe_controller.hpp"

void SafeController::Run() {
    int tfd;    //定时器描述符
    int efd;    //epoll描述符
    int fds;
    uint64_t value;
    struct epoll_event ev, *evptr;
    struct itimerspec time_intv; //用来存储时间

    tfd = timerfd_create(CLOCK_MONOTONIC, 0);   //创建定时器
    if (tfd == -1) return;

    time_intv.it_value.tv_sec = 1.;
    time_intv.it_value.tv_nsec = 1000 * 1000;
    time_intv.it_interval.tv_sec = 0;
    time_intv.it_interval.tv_nsec = time_intv.it_value.tv_nsec;

    timerfd_settime(tfd, 0, &time_intv, NULL);  //启动定时器

    efd = epoll_create1(0); //创建epoll实例
    if (efd == -1) close(tfd);

    evptr = (struct epoll_event *) calloc(1, sizeof(struct epoll_event));
    if (evptr == NULL) {
        close(tfd);
        close(efd);
    }

    ev.data.fd = tfd;
    ev.events = EPOLLIN;    //监听定时器读事件，当定时器超时时，定时器描述符可读。
    epoll_ctl(efd, EPOLL_CTL_ADD, tfd, &ev); //添加到epoll监听队列中
    while (start_thread_flag_) {
        fds = epoll_wait(efd, evptr, 1, -1);    //阻塞监听，直到有事件发生
        if (evptr[0].events & EPOLLIN) {
            int ret = read(evptr->data.fd, &value, sizeof(uint64_t));
            if (ret == -1) {
                continue;
            } else {
            }
        }
        run_cnt_++;
        current_time_ = GetTimestampMs() / 1000;
        if (!IsDriverStatusNormal()) {
            usr_cmd_->safe_control_mode = 2;
            driver_error_ts_ = current_time_;
            s10::cout << "Driver status error!" << s10::endl;
        }
        if (!IsJointDataNormal()) {
            usr_cmd_->safe_control_mode = 3;
            joint_data_error_ts_ = current_time_;
            s10::cout << "Joint data error!" << s10::endl;
        }
        if (run_cnt_ % 1000 == 0 && !IsMotorTempertureNormal()) {
            usr_cmd_->safe_control_mode = 2;
            s10::cout << "Motor temperture error!" << s10::endl;
        }
        if (!IsImuDataNormal()) {
            s10::cout << "IMU error!" << s10::endl;
            usr_cmd_->safe_control_mode = 2;
        }
        if (last_error_code_ != robot_error_state_.error_code) {
            if (robot_error_state_.error_code != 0) {
                s10::cout << "========== error_code ========>> " <<
                           s10::hex  << robot_error_state_.error_code << s10::endl;
                PrintRobotErrorState();
            }
            last_error_code_ = robot_error_state_.error_code;
        }
    }
}
