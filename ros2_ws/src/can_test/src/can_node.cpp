
#include <rclcpp/rclcpp.hpp>
#include "can_test/SocketCAN.hpp"

#include <memory>

class CANNode : public rclcpp::Node {
public:
    CANNode()
        : Node("can_node")
    {
        // can0を1Mbpsで初期化
        // 3番目の引数trueでip link設定を実行
        can_ = std::make_unique<SocketCAN>(
            "can0",
            1000000,
            true
        );

        // CAN受信コールバック
        can_->set_receive_callback(
            [this](const SocketCAN::Frame& frame) {

                RCLCPP_INFO(
                    this->get_logger(),
                    "CAN RX: ID=0x%X DLC=%u",
                    frame.id,
                    frame.dlc
                );

            }
        );

        // CAN受信開始
        can_->start();

        RCLCPP_INFO(
            this->get_logger(),
            "CAN interface initialized"
        );
    }

private:
    std::unique_ptr<SocketCAN> can_;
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
            rclcpp::get_logger("can_node"),
            "%s",
            e.what()
        );
    }

    rclcpp::shutdown();

    return 0;
}
