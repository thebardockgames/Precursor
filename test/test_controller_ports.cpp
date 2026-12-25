#include "game/system/hid/controller_ports.h"
#include "gtest/gtest.h"

// (AI-assisted)
namespace {
const ConnectedController kTouch{"touch", true};
const ConnectedController kPad{"pad"};
const ConnectedController kOther{"other"};
using Ports = std::unordered_map<int, int>;
using Saved = std::unordered_map<std::string, int>;
}  // namespace

TEST(ControllerPorts, TouchAlone) {
  Saved saved;
  EXPECT_EQ(assign_controller_ports({kTouch}, "", saved), (Ports{{0, 0}}));
  EXPECT_TRUE(saved.empty());
}

TEST(ControllerPorts, GamepadIsPlayerOneInAnyOrder) {
  Saved saved;
  EXPECT_EQ(assign_controller_ports({kTouch, kPad}, "", saved), (Ports{{0, 1}}));
  EXPECT_EQ(saved, (Saved{{"pad", 0}}));
  saved.clear();
  EXPECT_EQ(assign_controller_ports({kPad, kTouch}, "", saved), (Ports{{0, 0}}));
}

// What older versions left in the settings: the touch controls, or the gamepad, as player two.
TEST(ControllerPorts, IgnoresPortsSavedByOlderVersions) {
  Saved saved{{"pad", 0}, {"touch", 1}};
  EXPECT_EQ(assign_controller_ports({kTouch}, "", saved), (Ports{{0, 0}}));
  saved = {{"touch", 0}, {"pad", 1}};
  EXPECT_EQ(assign_controller_ports({kTouch, kPad}, "", saved), (Ports{{0, 1}}));
  EXPECT_EQ(assign_controller_ports({kTouch, kPad}, "touch", saved), (Ports{{0, 1}}));
}

TEST(ControllerPorts, WithoutTouchNothingChanges) {
  Saved saved;
  EXPECT_EQ(assign_controller_ports({kPad, kOther}, "", saved), (Ports{{0, 0}, {1, 1}}));
  EXPECT_EQ(saved, (Saved{{"pad", 0}, {"other", 1}}));
  EXPECT_EQ(assign_controller_ports({kOther, kPad}, "", saved), (Ports{{0, 1}, {1, 0}}));
  EXPECT_EQ(assign_controller_ports({kOther}, "", saved), (Ports{{1, 0}}));
  EXPECT_EQ(assign_controller_ports({kPad, kOther}, "other", saved).at(0), 1);
}
