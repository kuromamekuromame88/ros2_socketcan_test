
#include <rclcpp/rclcpp.hpp>
#include <can_msgs/msg/frame.hpp>

#include "can_test/SocketCAN.hpp"

#include <memory>
#include <algorithm>

class CANNode : public rclcpp::Node {
public:
    using CANFrame = can_msgs::msg::Frame;

    CANNode()
        : Node("can_interface")
    {
        // CANインターフェース初期化
        can_ = std::make_unique<SocketCAN>(
            "can0",
            1000000,
            true
        );

        // CAN受信 -> ROS 2 Publish
        rx_pub_ = create_publisher<CANFrame>(
            "/from_can_bus",
            100
        );

        // ROS 2 Subscribe -> CAN送信
        tx_sub_ = create_subscription<CANFrame>(
            "/to_can_bus",
            100,
            std::bind(
                &CANNode::tx_callback,
                this,
                std::placeholders::_1
            )
        );

        // CAN受信コールバック
        can_->set_receive_callback(
            [this](const SocketCAN::Frame& frame) {
                CANFrame msg;

                msg.id = frame.id;
                msg.is_extended = frame.extended;
                msg.is_rtr = false;
                msg.is_error = false;
                msg.dlc = frame.dlc;

                std::copy(
                    frame.data.begin(),
                    frame.data.end(),
                    msg.data.begin()
                );

                rx_pub_->publish(msg);
            }
        );

        can_->start();

        RCLCPP_INFO(
            get_logger(),
            "CAN Interface Node started"
        );
    }

private:
    std::unique_ptr<SocketCAN> can_;

    rclcpp::Publisher<CANFrame>::SharedPtr rx_pub_;

    rclcpp::Subscription<CANFrame>::SharedPtr tx_sub_;

    // ROS 2からCAN送信
    void tx_callback(
        const CANFrame::SharedPtr msg
    ) {
        if (msg->dlc > 8) {
            RCLCPP_WARN(
                get_logger(),
                "Invalid CAN DLC: %u",
                msg->dlc
            );
            return;
        }

        if (msg->is_rtr || msg->is_error) {
            RCLCPP_WARN(
                get_logger(),
                "RTR/Error frame is not supported yet"
            );
            return;
        }

        SocketCAN::Data data{};

        std::copy(
            msg->data.begin(),
            msg->data.begin() + msg->dlc,
            data.begin()
        );

        if (!can_->send(
            msg->id,
            data,
            msg->dlc,
            msg->is_extended
        )) {
            RCLCPP_ERROR(
                get_logger(),
                "CAN transmission failed"
            );
        }
    }
};

int main(int argc, char* argv[])
{
    rclcpp::init(argc, argv);

    try {
        auto node = std::make_shared<CANNode>();

        rclcpp::spin(node);
    }
    catch (const std::exception& e) {
        RCLCPP_ERROR(
            rclcpp::get_logger("can_interface"),
            "%s",
            e.what()
        );
    }

    rclcpp::shutdown();

    return 0;
}

