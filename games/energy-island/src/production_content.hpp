#pragma once

#include <array>
#include <string>
#include <string_view>
#include <vector>

namespace energy_island
{

class Game;

struct StoryTask
{
    std::string_view id;
    std::string title;
    std::string status;
    int place;
    std::vector<std::string> lines;
};

// 正式任务与叙事只查询同代事实，不建立第二套进度或经济奖励。
std::array<StoryTask, 8> story_tasks(const Game &game);
std::vector<std::string> record_story(const Game &game, int index);
std::vector<std::string> opening_story(const Game &game);
std::vector<std::string> ending_story(const Game &game, int page);

} // namespace energy_island
