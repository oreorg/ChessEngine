#pragma once
#include <format>
#include <functional>
#include <iostream>
#include <optional>
#include <string>

enum OptionType { SPIN, CHECK, BUTTON };

struct Option {
  OptionType type;
  std::string name;
  std::string default_val;
  size_t min;
  size_t max;
  std::function<void(const std::string value)> set_value;

  Option() = default;

  Option(OptionType _type, std::string _name, std::string _default_val, size_t _min,
    size_t _max, std::function<void(std::string value)> _set_value) {
    type        = _type;
    name        = _name;
    default_val = _default_val;
    min         = _min;
    max         = _max;
    set_value   = std::move(_set_value);
  }
};

namespace OptionHandler {

  inline std::string type_to_string(OptionType type) {
    switch (type) {
    case OptionType::SPIN: return "spin";
    case OptionType::CHECK: return "check";
    case OptionType::BUTTON: return "button";
    default: return "";
    }
  }

  inline void output(Option& option) {
    std::string text =
      std::format("option name {} type {}", option.name, type_to_string(option.type));
    switch (option.type) {
    case OptionType::SPIN:
      text += std::format(
        " default {} min {} max {}", option.default_val, option.min, option.max);
      break;
    case OptionType::CHECK:
      text += std::format(" default {}", option.default_val == "true" ? "true" : "false");
      break;
    default: break;
    }
    std::cout << text << std::endl;
  }

  inline Option* get_option(std::string name, std::vector<Option>& options) {
    for (Option& option : options) {
      if (option.name == name) {
        return &option;
      }
    }
    return nullptr;
  }

} // namespace OptionHandler