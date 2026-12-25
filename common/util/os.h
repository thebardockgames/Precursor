#pragma once

#include <cstddef>
#include <optional>
#include <string>

size_t get_peak_rss();
// RAM that can be used without swapping, in bytes. Only known on Linux and Android.
std::optional<size_t> get_available_memory();
// Give memory that was freed, but that the allocator is holding on to, back to the system.
void release_free_memory();
void setup_cpu_info();

struct CpuInfo {
  bool initialized = false;
  bool has_avx = false;
  bool has_avx2 = false;

  std::string brand;
  std::string model;
};

CpuInfo& get_cpu_info();

std::optional<double> get_macos_major_version();
