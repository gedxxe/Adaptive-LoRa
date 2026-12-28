cd <SCRATCH>/tree
g++ -std=c++17 -O2 -Iinclude -Isrc -o <SCRATCH>/bin/y tools/experiments/engine/lora_experiment.cpp src/app/adr_policy.cpp src/common/protocol/freshness_scheduler.cpp src/common/protocol/multiclient_protocol.cpp src/common/protocol/frame_codec.cpp src/common/radio/airtime_accountant.cpp
