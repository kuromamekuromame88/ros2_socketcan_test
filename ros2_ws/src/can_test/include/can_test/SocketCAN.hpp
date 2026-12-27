
#pragma once

#include <linux/can.h>
#include <linux/can/raw.h>

#include <net/if.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
#include <poll.h>

#include <cstring>
#include <cerrno>
#include <stdexcept>
#include <string>
#include <thread>
#include <atomic>
#include <array>
#include <cstdint>
#include <functional>
#include <vector>
#include <utility>

class SocketCAN {
public:
    using Data = std::array<uint8_t, 8>;

    struct Frame {
        uint32_t id;
        uint8_t dlc;
        bool extended;
        Data data;
    };

    using ReceiveCallback =
        std::function<void(const Frame&)>;

    // コンストラクタ
    //
    // interface_name : CANインターフェース名
    // bitrate        : 通信速度 [bps]
    // configure      : インターフェースを自動初期化するか
    explicit SocketCAN(
        const std::string& interface_name = "can0",
        uint32_t bitrate = 1000000,
        bool configure = true
    )
        : interface_name_(interface_name)
    {
        if (interface_name.empty() ||
            interface_name.size() >= IFNAMSIZ) {
            throw std::invalid_argument(
                "Invalid CAN interface name"
            );
        }

        if (bitrate == 0) {
            throw std::invalid_argument(
                "Invalid CAN bitrate"
            );
        }

        // CANインターフェース初期化
        if (configure) {
            configure_interface(bitrate);
        }

        // SocketCANソケット生成
        socket_fd_ = socket(
            PF_CAN,
            SOCK_RAW,
            CAN_RAW
        );

        if (socket_fd_ < 0) {
            throw std::runtime_error(
                "CAN socket creation failed"
            );
        }

        // インターフェース情報取得
        struct ifreq ifr {};

        std::strncpy(
            ifr.ifr_name,
            interface_name.c_str(),
            IFNAMSIZ - 1
        );

        if (ioctl(
            socket_fd_,
            SIOCGIFINDEX,
            &ifr
        ) < 0) {
            close(socket_fd_);
            socket_fd_ = -1;

            throw std::runtime_error(
                "CAN interface lookup failed"
            );
        }

        // CANインターフェースに接続
        struct sockaddr_can addr {};

        addr.can_family = AF_CAN;
        addr.can_ifindex = ifr.ifr_ifindex;

        if (bind(
            socket_fd_,
            reinterpret_cast<struct sockaddr*>(&addr),
            sizeof(addr)
        ) < 0) {
            close(socket_fd_);
            socket_fd_ = -1;

            throw std::runtime_error(
                "CAN bind failed"
            );
        }
    }

    ~SocketCAN()
    {
        stop();

        if (socket_fd_ >= 0) {
            close(socket_fd_);
        }
    }

    // コピー禁止
    SocketCAN(const SocketCAN&) = delete;
    SocketCAN& operator=(const SocketCAN&) = delete;

    // CAN送信
    bool send(
        uint32_t id,
        const Data& data,
        uint8_t dlc,
        bool extended = true
    ) {
        if (socket_fd_ < 0 || dlc > 8) {
            return false;
        }

        struct can_frame frame {};

        if (extended) {
            frame.can_id =
                (id & CAN_EFF_MASK) | CAN_EFF_FLAG;
        } else {
            frame.can_id =
                id & CAN_SFF_MASK;
        }

        frame.len = dlc;

        std::memcpy(
            frame.data,
            data.data(),
            dlc
        );

        return write(
            socket_fd_,
            &frame,
            sizeof(frame)
        ) == sizeof(frame);
    }

    // 受信コールバック登録
    void set_receive_callback(
        ReceiveCallback callback
    ) {
        receive_callback_ = std::move(callback);
    }

    // 受信開始
    void start()
    {
        if (running_) return;

        running_ = true;

        rx_thread_ = std::thread(
            &SocketCAN::receive_loop,
            this
        );
    }

    // 受信停止
    void stop()
    {
        running_ = false;

        if (rx_thread_.joinable()) {
            rx_thread_.join();
        }
    }

private:
    int socket_fd_ = -1;

    std::string interface_name_;

    std::atomic<bool> running_{false};
    std::thread rx_thread_;

    ReceiveCallback receive_callback_;

    // ipコマンドを安全に実行
    static void execute_ip(
        const std::vector<std::string>& args
    ) {
        pid_t pid = fork();

        if (pid < 0) {
            throw std::runtime_error(
                "fork failed"
            );
        }

        if (pid == 0) {
            std::vector<char*> argv;

            for (const auto& arg : args) {
                argv.push_back(
                    const_cast<char*>(arg.c_str())
                );
            }

            argv.push_back(nullptr);

            execvp("ip", argv.data());

            _exit(127);
        }

        int status = 0;
        pid_t result;

        do {
            result = waitpid(pid, &status, 0);
        } while (result < 0 && errno == EINTR);

        if (result < 0 ||
            !WIFEXITED(status) ||
            WEXITSTATUS(status) != 0) {
            throw std::runtime_error(
                "ip command execution failed"
            );
        }
    }

    // CANインターフェース初期化
    void configure_interface(uint32_t bitrate)
    {
        const std::string dev = interface_name_;

        // インターフェース停止
        execute_ip({
            "ip", "link", "set",
            "dev", dev, "down"
        });

        // ビットレート設定
        execute_ip({
            "ip", "link", "set",
            "dev", dev,
            "type", "can",
            "bitrate", std::to_string(bitrate)
        });

        // インターフェース有効化
        execute_ip({
            "ip", "link", "set",
            "dev", dev, "up"
        });
    }

    // 受信処理
    void receive_loop()
    {
        while (running_) {
            struct pollfd pfd {};

            pfd.fd = socket_fd_;
            pfd.events = POLLIN;

            int ret = poll(&pfd, 1, 100);

            if (!running_) break;

            if (ret <= 0) {
                continue;
            }

            if (!(pfd.revents & POLLIN)) {
                continue;
            }

            struct can_frame raw {};

            ssize_t n = read(
                socket_fd_,
                &raw,
                sizeof(raw)
            );

            if (n != sizeof(raw)) {
                continue;
            }

            Frame frame {};

            frame.extended =
                raw.can_id & CAN_EFF_FLAG;

            frame.id = frame.extended
                ? raw.can_id & CAN_EFF_MASK
                : raw.can_id & CAN_SFF_MASK;

            frame.dlc = raw.len;

            std::memcpy(
                frame.data.data(),
                raw.data,
                frame.dlc
            );

            on_receive(frame);
        }
    }

    // 受信コールバック
    void on_receive(const Frame& frame)
    {
        if (receive_callback_) {
            receive_callback_(frame);
        }
    }
};
