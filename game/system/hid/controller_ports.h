#pragma once

#include <string>
#include <unordered_map>
#include <vector>

// Which player each connected controller plays as, apart from SDL so it can be tested. (AI-assisted)
struct ConnectedController {
  std::string guid;
  bool is_touch = false;  // Android's on-screen controls
};

// Returns port -> index in `controllers`. Controllers go to the port saved for them, or to the next
// one, which is then saved.
//
// The on-screen controls always play as port 0, next to any gamepad, so they have no saved port. When
// they are present, port 0 always has a controller: older versions counted them as one more gamepad,
// and saved the real one (or them) as the second player, who does not move Jak.
inline std::unordered_map<int, int> assign_controller_ports(
    const std::vector<ConnectedController>& controllers,
    const std::string& last_selected_guid,
    std::unordered_map<std::string, int>& saved_ports) {
  std::unordered_map<int, int> ports;
  int next_port = 0;
  int touch_idx = -1;
  for (int i = 0; i < (int)controllers.size(); i++) {
    const auto& controller = controllers[i];
    if (controller.is_touch) {
      touch_idx = i;
      continue;
    }
    // Though it's possible for a user to assign multiple controllers to the same port, so the last
    // one wins
    const auto port = saved_ports.try_emplace(controller.guid, next_port).first->second;
    ports[port] = i;
    next_port++;
  }

  // If the controller that was last selected to be port 0 is around, prioritize it
  if (!last_selected_guid.empty()) {
    for (int i = 0; i < (int)controllers.size(); i++) {
      if (!controllers[i].is_touch && controllers[i].guid == last_selected_guid) {
        ports[0] = i;
        saved_ports[last_selected_guid] = 0;
        break;
      }
    }
  }

  if (touch_idx >= 0 && ports.find(0) == ports.end()) {
    if (ports.empty()) {
      ports[0] = touch_idx;
    } else {
      auto lowest = ports.begin();
      for (auto it = ports.begin(); it != ports.end(); ++it) {
        if (it->first < lowest->first) {
          lowest = it;
        }
      }
      const int gamepad_idx = lowest->second;
      ports.erase(lowest);
      ports[0] = gamepad_idx;
    }
  }
  return ports;
}
