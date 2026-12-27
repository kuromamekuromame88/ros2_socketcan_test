#!/bin/bash

#can周りのセットアップ用のシェルスクリプト

apt update
apt install -y iproute2 can-utils build-essential cmake python3-colcon-common-extensions nano

source /opt/ros/lyrical/setup.bash
