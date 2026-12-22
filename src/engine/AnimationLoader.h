#pragma once

#include <SFML/Graphics.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <optional>
#include <unordered_map>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

struct SpriteAnimation
{
	std::string texturePath;
	float frameDuration = 0.0f;
	float scale = 1.0f;
	std::vector<sf::IntRect> frames;
};

struct AnimationParseState
{
	SpriteAnimation animation;
	bool texturePathRead = false;
	bool frameDurationRead = false;
	bool scaleRead = false;
};

inline bool ParseAnimationDirective(const std::string& path, std::size_t lineNumber,
	const std::string& directive, std::istringstream& lineStream, AnimationParseState& state)
{
	SpriteAnimation& loadedAnimation = state.animation;
	if (directive == "texture")
	{
		if (state.texturePathRead || !(lineStream >> loadedAnimation.texturePath) || loadedAnimation.texturePath.empty())
		{
			std::fprintf(stderr, "Invalid or duplicate texture directive at %s:%zu\n", path.c_str(), lineNumber);
			return false;
		}
		state.texturePathRead = true;
	}
	else if (directive == "frame_duration")
	{
		if (state.frameDurationRead || !(lineStream >> loadedAnimation.frameDuration) ||
			!std::isfinite(loadedAnimation.frameDuration) || loadedAnimation.frameDuration <= 0.0f)
		{
			std::fprintf(stderr, "Invalid or duplicate frame_duration directive at %s:%zu\n", path.c_str(), lineNumber);
			return false;
		}
		state.frameDurationRead = true;
	}
	else if (directive == "scale")
	{
		if (state.scaleRead || !(lineStream >> loadedAnimation.scale) ||
			!std::isfinite(loadedAnimation.scale) || loadedAnimation.scale <= 0.0f)
		{
			std::fprintf(stderr, "Invalid or duplicate scale directive at %s:%zu\n", path.c_str(), lineNumber);
			return false;
		}
		state.scaleRead = true;
	}
	else if (directive == "frame")
	{
		int x = 0;
		int y = 0;
		int width = 0;
		int height = 0;
		if (!(lineStream >> x >> y >> width >> height) || x < 0 || y < 0 || width <= 0 || height <= 0)
		{
			std::fprintf(stderr, "Invalid frame rectangle at %s:%zu\n", path.c_str(), lineNumber);
			return false;
		}
		loadedAnimation.frames.push_back({ { x, y }, { width, height } });
	}
	else
	{
		std::fprintf(stderr, "Unknown animation directive '%s' at %s:%zu\n", directive.c_str(), path.c_str(), lineNumber);
		return false;
	}

	std::string trailingToken;
	if (lineStream >> trailingToken)
	{
		std::fprintf(stderr, "Unexpected value '%s' at %s:%zu\n", trailingToken.c_str(), path.c_str(), lineNumber);
		return false;
	}
	return true;
}

inline bool IsCompleteAnimation(const AnimationParseState& state)
{
	return state.texturePathRead && state.frameDurationRead && !state.animation.frames.empty();
}

// ANIM 1 describes a single animation.
inline bool LoadAnimationFromFile(const std::string& path, SpriteAnimation& animation)
{
	std::ifstream file(path);
	if (!file)
	{
		std::fprintf(stderr, "Failed to open animation file: %s\n", path.c_str());
		return false;
	}
	AnimationParseState state;
	bool headerRead = false;
	std::string line;
	std::size_t lineNumber = 0;
	while (std::getline(file, line))
	{
		++lineNumber;
		std::istringstream lineStream(line);
		std::string directive;
		if (!(lineStream >> directive) || directive.front() == '#') continue;
		if (!headerRead)
		{
			unsigned int version = 0;
			std::string extra;
			if (directive != "ANIM" || !(lineStream >> version) || version != 1 || (lineStream >> extra))
			{
				std::fprintf(stderr, "Invalid animation header at %s:%zu (expected ANIM 1)\n", path.c_str(), lineNumber);
				return false;
			}
			headerRead = true;
		}
		else if (!ParseAnimationDirective(path, lineNumber, directive, lineStream, state)) return false;
	}
	if (file.bad() || !headerRead || !IsCompleteAnimation(state))
	{
		std::fprintf(stderr, "Animation file is unreadable or missing required data: %s\n", path.c_str());
		return false;
	}
	animation = std::move(state.animation);
	return true;
}

template<std::size_t N>
inline bool LoadAnimationSetFromFile(const std::string& path, const std::array<std::string, N>& names,
	std::size_t requiredCount, std::array<std::optional<SpriteAnimation>, N>& animations)
{
	std::ifstream file(path);
	if (!file)
	{
		std::fprintf(stderr, "Failed to open animation set: %s\n", path.c_str());
		return false;
	}
	if (requiredCount > names.size())
	{
		std::fprintf(stderr, "Invalid animation set requirements: %s\n", path.c_str());
		return false;
	}
	std::array<std::optional<SpriteAnimation>, N> loaded;
	AnimationParseState state;
	std::size_t current = names.size();
	bool headerRead = false;
	std::string line;
	std::size_t lineNumber = 0;
	while (std::getline(file, line))
	{
		++lineNumber;
		std::istringstream lineStream(line);
		std::string directive;
		if (!(lineStream >> directive) || directive.front() == '#') continue;
		if (!headerRead)
		{
			unsigned int version = 0;
			std::string extra;
			if (directive != "ANIM" || !(lineStream >> version) || version != 2 || (lineStream >> extra))
			{
				std::fprintf(stderr, "Invalid animation set header at %s:%zu (expected ANIM 2)\n", path.c_str(), lineNumber);
				return false;
			}
			headerRead = true;
		}
		else if (directive == "animation")
		{
			std::string name, extra;
			if (!(lineStream >> name) || (lineStream >> extra))
			{
				std::fprintf(stderr, "Invalid animation name at %s:%zu\n", path.c_str(), lineNumber);
				return false;
			}
			if (current != names.size())
			{
				if (!IsCompleteAnimation(state))
				{
					std::fprintf(stderr, "Incomplete animation '%s' at %s:%zu\n", names[current].c_str(), path.c_str(), lineNumber);
					return false;
				}
				loaded[current] = std::move(state.animation);
				state = AnimationParseState{};
			}
			for (char& character : name)
				if (character == '-') character = '_';
			current = names.size();
			for (std::size_t i = 0; i < names.size(); ++i)
				if (names[i] == name) { current = i; break; }
			if (current == names.size() || loaded[current])
			{
				std::fprintf(stderr, "Unknown or duplicate animation '%s' at %s:%zu\n", name.c_str(), path.c_str(), lineNumber);
				return false;
			}
		}
		else if (current == names.size())
		{
			std::fprintf(stderr, "Animation directive outside a section at %s:%zu\n", path.c_str(), lineNumber);
			return false;
		}
		else if (!ParseAnimationDirective(path, lineNumber, directive, lineStream, state)) return false;
	}
	if (file.bad() || !headerRead || current == names.size() || !IsCompleteAnimation(state))
	{
		std::fprintf(stderr, "Animation set is unreadable or missing required data: %s\n", path.c_str());
		return false;
	}
	loaded[current] = std::move(state.animation);
	for (std::size_t i = 0; i < requiredCount; ++i)
	{
		if (!loaded[i])
		{
			std::fprintf(stderr, "Missing animation '%s': %s\n", names[i].c_str(), path.c_str());
			return false;
		}
	}
	animations = std::move(loaded);
	return true;
}

inline constexpr std::size_t NpcStaticClip = 8;
inline constexpr std::size_t NpcHitClip = 9;
inline constexpr std::size_t NpcAttackClip = 10;
using NpcAnimations = std::array<std::optional<SpriteAnimation>, 14>;
inline bool LoadNpcAnimationsFromFile(const std::string& path, NpcAnimations& animations)
{
	const std::array<std::string, 14> names{ "idle_down", "idle_up", "idle_left", "idle_right",
		"walk_down", "walk_up", "walk_left", "walk_right", "static", "hit",
		"attack_down", "attack_up", "attack_left", "attack_right" };
	NpcAnimations loaded;
	if (!LoadAnimationSetFromFile(path, names, 0, loaded)) return false;
	if (loaded[NpcStaticClip])
	{
		if (loaded[NpcStaticClip]->frames.size() != 1 ||
			std::any_of(loaded.begin(), loaded.begin() + NpcStaticClip, [](const auto& clip) { return clip.has_value(); }))
		{
			std::fprintf(stderr, "Static NPC requires one static frame and no idle/walk clips: %s\n", path.c_str());
			return false;
		}
	}
	else
	{
		for (std::size_t i = 0; i < 4; ++i)
			if (!loaded[i])
			{
				std::fprintf(stderr, "Missing NPC idle animation '%s': %s\n", names[i].c_str(), path.c_str());
				return false;
			}
	}
	animations = std::move(loaded);
	return true;
}

inline const NpcAnimations* GetNpcAnimations(const std::string& spritePath)
{
	static std::unordered_map<std::string, std::optional<NpcAnimations>> cache;
	auto found = cache.find(spritePath);
	if (found == cache.end())
	{
		const std::string path = "Assets/Animations/Characters/" + std::filesystem::path(spritePath).stem().string() + ".anim";
		std::error_code ec;
		std::optional<NpcAnimations> loaded;
		if (std::filesystem::exists(path, ec))
		{
			NpcAnimations animations;
			if (LoadNpcAnimationsFromFile(path, animations)) loaded = std::move(animations);
		}
		if (ec) std::fprintf(stderr, "Failed to inspect NPC animation: %s (%s)\n", path.c_str(), ec.message().c_str());
		found = cache.emplace(spritePath, std::move(loaded)).first;
	}
	return found->second ? &*found->second : nullptr;
}

inline constexpr std::size_t PlayerHitClip = 16;
inline constexpr std::size_t PlayerBlockClip = 20;
inline constexpr std::size_t PlayerKneelClip = 24;
using PlayerAnimations = std::array<std::optional<SpriteAnimation>, 28>;
inline bool LoadPlayerAnimationsFromFile(const std::string& path, PlayerAnimations& animations)
{
	const std::array<std::string, 28> names{ "idle_down", "idle_up", "idle_left", "idle_right",
		"walk_down", "walk_up", "walk_left", "walk_right", "walk_northwest", "walk_northeast",
		"walk_southwest", "walk_southeast", "attack_down", "attack_up", "attack_left", "attack_right",
		"hit_down", "hit_up", "hit_left", "hit_right", "block_down", "block_up", "block_left", "block_right",
		"kneel_down", "kneel_up", "kneel_left", "kneel_right" };
	PlayerAnimations loaded;
	if (!LoadAnimationSetFromFile(path, names, names.size(), loaded)) return false;
	for (std::size_t i = PlayerHitClip; i < PlayerKneelClip; ++i)
		if (loaded[i]->frames.size() != 1)
		{
			std::fprintf(stderr, "Player reaction animation '%s' must have exactly one frame: %s\n", names[i].c_str(), path.c_str());
			return false;
		}
	animations = std::move(loaded);
	return true;
}

inline const PlayerAnimations& GetPlayerAnimations()
{
	static const PlayerAnimations animations = []
	{
		PlayerAnimations loaded;
		LoadPlayerAnimationsFromFile("Assets/Animations/Characters/player.anim", loaded);
		return loaded;
	}();
	return animations;
}
