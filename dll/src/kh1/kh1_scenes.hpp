#pragma once
// Scenes that move their world's story on and never say they can be skipped: nobody may see one of them alone (SceneGate).
// From the rooms' files: numbered programs that take the scripts' camera and write a variable from 0xB00 to 0xB0F.

#include <cstdint>

namespace kh1coop::game {

struct StoryScene { std::uint8_t world, room, set, scene; };
constexpr StoryScene kStoryScenes[] = {
    // Long ones that end in another room, without such a variable: Leon's talk before the Heartless break in, and one in room 18
    {3, 5, 2, 2}, {3, 18, 0, 2},
    // Destiny Islands
    {1, 0, 0, 2}, {1, 2, 0, 4}, {1, 5, 0, 1}, {1, 5, 0, 2}, {1, 5, 0, 3},
    // Traverse Town
    {3, 0, 2, 1}, {3, 0, 2, 2}, {3, 0, 3, 1}, {3, 0, 3, 2}, {3, 0, 3, 99}, {3, 0, 5, 2}, {3, 0, 5, 3}, {3, 0, 5, 4},
    {3, 0, 5, 5}, {3, 0, 5, 6}, {3, 1, 2, 1}, {3, 2, 4, 1}, {3, 4, 2, 1}, {3, 5, 2, 1}, {3, 10, 2, 3}, {3, 19, 0, 2},
    {3, 22, 2, 2}, {3, 22, 3, 1}, {3, 24, 2, 1}, {3, 25, 2, 1}, {3, 25, 3, 1},
    // Wonderland
    {4, 3, 1, 2}, {4, 0, 0, 1}, {4, 0, 0, 50}, {4, 0, 12, 50}, {4, 0, 13, 50}, {4, 1, 0, 1}, {4, 1, 0, 3}, {4, 2, 0, 1}, {4, 2, 0, 2},
    {4, 3, 0, 1}, {4, 3, 1, 6}, {4, 3, 1, 9}, {4, 6, 14, 1}, {4, 7, 14, 5}, {4, 8, 14, 5}, {4, 9, 14, 1},
    // Agrabah
    {8, 0, 4, 1}, {8, 0, 13, 1},
    // Atlantica
    {9, 1, 0, 1}, {9, 1, 0, 3}, {9, 1, 0, 4}, {9, 13, 0, 1}, {9, 13, 2, 1}, {9, 13, 3, 1}, {9, 16, 0, 1}, {9, 16, 0, 2},
    // Halloween Town
    {10, 0, 1, 1}, {10, 0, 2, 1}, {10, 0, 2, 2}, {10, 0, 2, 3}, {10, 2, 1, 1}, {10, 2, 1, 2},
    // Olympus
    {11, 1, 0, 1}, {11, 1, 0, 3}, {11, 1, 2, 1}, {11, 1, 3, 1}, {11, 1, 4, 50}, {11, 2, 0, 12}, {11, 2, 0, 14}, {11, 2, 0, 16},
    {11, 2, 0, 20}, {11, 2, 0, 21}, {11, 2, 0, 31}, {11, 2, 1, 2}, {11, 2, 3, 1}, {11, 3, 0, 1}, {11, 3, 0, 2}, {11, 6, 1, 1},
    {11, 6, 1, 2},
    // End of the World
    {16, 26, 0, 1}, {16, 30, 0, 1}, {16, 30, 0, 2}, {16, 30, 0, 4},
};

// Small talk that has a number all the same: a few words, nothing written, given or opened. Started by talking, it is that player's own.
constexpr StoryScene kSmallTalks[] = {
    {3, 0, 4, 2}, {3, 0, 5, 1}, {3, 0, 5, 7}, {3, 10, 2, 2}, {3, 18, 0, 1}, {3, 19, 0, 4}, {3, 22, 3, 3}, {3, 22, 3, 4},
    {4, 1, 0, 5}, {4, 3, 0, 2}, {4, 3, 0, 3}, {4, 3, 1, 3}, {4, 3, 1, 4}, {4, 3, 1, 7}, {4, 3, 1, 8}, {4, 7, 14, 2},
    {4, 7, 14, 3}, {4, 7, 14, 4}, {4, 8, 14, 2}, {4, 8, 14, 3}, {4, 8, 14, 4}, {11, 1, 4, 2}, {11, 2, 1, 1}, {11, 6, 6, 1},
};

// Scenes to the game that only hold the talks of a place while one walks about as ever, for as long as one likes: the Queen's court
// between the two hearings. To us there is no scene then.
constexpr StoryScene kWalks[] = {{4, 3, 1, 1}};

template <int N>
constexpr bool Among(const StoryScene (&list)[N], std::uint32_t world, std::uint32_t room, std::uint32_t set, int scene) {
    for (const StoryScene& s : list)
        if (s.world == world && s.room == room && s.set == set && s.scene == scene) return true;
    return false;
}
constexpr bool MovesStory(std::uint32_t world, std::uint32_t room, std::uint32_t set, int scene) { return Among(kStoryScenes, world, room, set, scene); }
constexpr bool SmallTalk(std::uint32_t world, std::uint32_t room, std::uint32_t set, int scene) { return Among(kSmallTalks, world, room, set, scene); }

constexpr bool WalkScene(std::uint32_t world, std::uint32_t room, std::uint32_t set, int scene) { return Among(kWalks, world, room, set, scene); }

}  // namespace
