#pragma once

#include <SFML/Audio.hpp>

#include <optional>
#include <string>

class SoundEffects
{
public:
	// Loads all required effects and prepares their playback instances.
	bool Load(std::string& failedAsset)
	{
		if (!clickBuffer.loadFromFile("Assets/Sounds/UI/click.wav"))
		{
			failedAsset = "Assets/Sounds/UI/click.wav";
			return false;
		}
		click.emplace(clickBuffer);
		click->setVolume(50.0f);

		if (!attackBuffer.loadFromFile("Assets/Sounds/Combat/attack.wav"))
		{
			failedAsset = "Assets/Sounds/Combat/attack.wav";
			return false;
		}
		attack.emplace(attackBuffer);
		attack->setVolume(60.0f);
		enemyAttack.emplace(attackBuffer);
		enemyAttack->setVolume(60.0f);

		if (!footstepBuffer.loadFromFile("Assets/Sounds/Movement/footstep.wav"))
		{
			failedAsset = "Assets/Sounds/Movement/footstep.wav";
			return false;
		}
		footstep.emplace(footstepBuffer);
		footstep->setVolume(30.0f);
		footstep->setLooping(true);

		if (!coinPickupBuffer.loadFromFile("Assets/Sounds/Items/coin_pickup.wav"))
		{
			failedAsset = "Assets/Sounds/Items/coin_pickup.wav";
			return false;
		}
		coinPickup.emplace(coinPickupBuffer);
		coinPickup->setVolume(50.0f);
		return true;
	}

	// Plays the click sound when it has been loaded.
	void PlayClick()
	{
		if (click) click->play();
	}

	// Plays once when a new player attack starts, with a small pitch cycle between swings.
	void PlayAttack()
	{
		if (attack)
		{
			constexpr float pitchVariants[] = { 0.96f, 1.0f, 1.04f };
			attack->setPitch(pitchVariants[nextAttackPitch]);
			attack->play();
			nextAttackPitch = (nextAttackPitch + 1) % 3;
		}
	}

	void PlayEnemyHit()
	{
		if (enemyAttack) enemyAttack->play();
	}

	void PlayCoinPickup()
	{
		if (coinPickup) coinPickup->play();
	}

	// Plays the continuous footstep recording while the player is moving.
	void UpdateFootsteps(bool moving, bool sprinting)
	{
		if (!footstep) return;

		if (!moving)
		{
			footstep->stop();
			return;
		}

		footstep->setPitch(sprinting ? 0.42f / 0.27f : 1.0f);
		if (footstep->getStatus() != sf::SoundSource::Status::Playing)
		{
			footstep->play();
		}
	}

private:
	sf::SoundBuffer clickBuffer;
	sf::SoundBuffer attackBuffer;
	sf::SoundBuffer footstepBuffer;
	sf::SoundBuffer coinPickupBuffer;
	std::optional<sf::Sound> click;
	std::optional<sf::Sound> attack;
	std::optional<sf::Sound> enemyAttack;
	std::optional<sf::Sound> footstep;
	std::optional<sf::Sound> coinPickup;
	int nextAttackPitch = 0;
};
