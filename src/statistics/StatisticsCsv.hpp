#pragma once

#include "Statistics.hpp"
#include <filesystem>
#include <vector>

void writeStatisticsCsv(const std::filesystem::path& filename,
                        const std::vector<MonthlyStatistics>& history, bool study = false);
