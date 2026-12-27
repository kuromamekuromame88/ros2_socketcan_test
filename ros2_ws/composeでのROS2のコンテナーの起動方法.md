# composeでのROS2のコンテナーの起動方法
## 注意
このドキュメント内のコマンドでは、実行環境の都合でユーザーをdockerグループに追加しているためsudoを省略しています。権限設定に応じてsudoをコマンドの文頭につけてください。

## 基本の操作
composeでのコンテナーの起動(compose設定のyamlをおいている場所で実行すること)
```bash
docker compose up -d
```

実行中のcomposeの停止
```bash
docker compose down
```

## 実行後にコンテナーを自動で消去する場合
```bash
docker compose run --rm ros2
```

## パッケージのビルド、実行
```bash
# 最初にワークスペースのフォルダのルートに移動すること

# すでに作成されている生成物を削除する
rm -rf build install log

# ROS2の環境設定を読み込む(とても大事!!ament関係が読み込まれていない場合はこれが未実行であることが多い)
source /opt/ros/lyrical/setup.bash

# ビルドの開始
colcon build --packages-select can_test

# ビルドしたものを読み込む
source install/setup.bash

# 実行
ros2 run パッケージ名 ノード名
```