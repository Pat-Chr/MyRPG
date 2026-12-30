#pragma once

#include <algorithm>
#include <string>
#include <vector>

// ID from the shader registry; this structure manages only effect-instance runtime state.
using MagicEffectType = std::string;

struct MagicEffect
{
	MagicEffectType type;
	float x;
	float y;
	float elapsed = 0.0f;
	float duration = 1.5f;
};

struct MagicLightningLink
{
	float startX, startY, endX, endY;
	float elapsed = 0.0f;
	static constexpr float duration = 0.4f;
};

struct MagicEffects
{
	std::vector<MagicEffect> active;
	std::vector<MagicLightningLink> lightningLinks;
};

// Adds a timed effect instance at the supplied world position.
inline void StartMagicEffect(MagicEffects& effects, MagicEffectType type, float x, float y)
{
	effects.active.push_back({ type, x, y });
}

// Advances active effect timers and removes instances that have expired.
inline void UpdateMagicEffects(MagicEffects& effects, float deltaTime)
{
	for (MagicEffect& effect : effects.active)
	{
		effect.elapsed += deltaTime;
	}

	std::erase_if(effects.active, [](const MagicEffect& effect)
	{
		return effect.elapsed >= effect.duration;
	});
	for (MagicLightningLink& link : effects.lightningLinks) link.elapsed += deltaTime;
	std::erase_if(effects.lightningLinks, [](const MagicLightningLink& link)
	{
		return link.elapsed >= MagicLightningLink::duration;
	});
}

// Removes all active effect instances, such as when a map is replaced.
inline void ClearMagicEffects(MagicEffects& effects)
{
	effects.active.clear();
	effects.lightningLinks.clear();
}
