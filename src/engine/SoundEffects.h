#pragma once

#include <SFML/Audio.hpp>

#include <optional>

class SoundEffects
{
public:
	// Loads the UI click sound and prepares its playback instance.
	bool Load()
	{
		if (!clickBuffer.loadFromFile("Assets/Sounds/UI/click.wav")) return false;
		click.emplace(clickBuffer);
		click->setVolume(50.0f);
		return true;
	}

	// Plays the click sound when it has been loaded.
	void PlayClick()
	{
		if (click) click->play();
	}

private:
	sf::SoundBuffer clickBuffer;
	std::optional<sf::Sound> click;
};
