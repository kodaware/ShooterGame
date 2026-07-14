#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <cstdlib> // random number functions
#include <ctime>   // time functions for seeding random number generator

// Window
const int WINDOW_WIDTH = 1024;	 // window width in pixels
const int WINDOW_HEIGHT = 600;	 // window height in pixels

// Speeds(pixels per frame)
const float PLAYER_SPEED = 5.0f;		 
const float LASER_SPEED = 5.0f;		 
const float ALIEN_MIN_SPEED = 2.0f;
const float ALIEN_MAX_SPEED = 5.0f;

// Pool sizes
const int MAX_LASERS = 3;
const int MAX_ALIENS = 12;

// Scoring
const int START_LIVES = 3;
const int POINTS_PER_HIT = 10;

struct Player
{
	float x, y; // position
	float w, h; // width and height
	int lives;  // number of lives
};

struct Laser
{
	float x, y; // position	
	bool active; // is the laser currently active (fired)
};

struct Alien
{
	float x, y; // position
	float w, h; // width and height
	float speed; // speed of the alien
	bool active; // is the alien currently active (on screen)
};

// Random float between lo and hi
float randFloat(float lo, float hi) 
{
	float t = (float)rand() / (float)RAND_MAX; // random float between 0 and 1
	return lo + t * (hi - lo);
}

// Do two axis-aligned rectangles overlap? (AABB collision detection)
bool rectsOverlap(float ax, float ay, float aw, float ah, float bx, float by, float bw, float bh) 
{
	return (ax < bx + bw && ax + aw > bx && ay < by + bh && ay + ah > by);
}

// Place an alien just off the right edge at a random height and speed
void spawnAlien(Alien& a) 
{
	a.w = 48.0f;
	a.h = 48.0f;
	a.x = (float)WINDOW_WIDTH + randFloat(0.0f, 200.0f); // stagger spawns
	a.y = randFloat(0.0f, (float)(WINDOW_HEIGHT - (int)a.h)); // random y position within window
	a.speed = randFloat(ALIEN_MIN_SPEED, ALIEN_MAX_SPEED);
	a.active = true;
}

// Reset everything back to a fresh game
void resetGame(Player& p, Laser lasers[], Alien aliens[], int& score)
{
	// Reset player position and lives
	p.w = 64.0f;
	p.h = 48.0f;
	p.x = 40.0f;
	p.y = (WINDOW_HEIGHT - p.h) * 0.5f;
	p.lives = START_LIVES;

	// Reset all lasers and aliens, in the pools, to inactive
	for (int i = 0; i < MAX_LASERS; ++i) lasers[i].active = false;
	for (int i = 0; i < MAX_ALIENS; ++i) aliens[i].active = false;

	// Reset score
	score = 0;
}

int main(int argc, char* argv[])
{
	// Initialize SDL
	if (!SDL_Init(SDL_INIT_VIDEO))
	{
		SDL_Log("Failed to initialize SDL: %s", SDL_GetError());
		return 1;
	}
	SDL_Window* window = SDL_CreateWindow(
		"SDL3 Game", 
		WINDOW_WIDTH, WINDOW_HEIGHT, 
		0 // flags: 0 means a plain default window
	);
	if (!window)
	{
		SDL_Log("Failed to create window: %s", SDL_GetError());
		SDL_Quit();
		return 1;
	}
	SDL_Renderer* renderer = SDL_CreateRenderer(window, nullptr);
	if (!renderer)
	{
		SDL_Log("Failed to create renderer: %s", SDL_GetError());
		SDL_DestroyWindow(window);
		SDL_Quit();
		return 1;
	}

	// Seed the random number generator with the current time
	srand((unsigned int)time(nullptr));

	// Initial game state
	Player player;
	Laser lasers[MAX_LASERS];
	Alien aliens[MAX_ALIENS];
	int score = 0;
	int highScore = 0;
	bool gameOver = false;

	// Reset the game to its initial state
	resetGame(player, lasers, aliens, score);

	bool spaceWasDown = false; // use to track the previous state of the space key for firing lasers

	Uint64 lastTime = SDL_GetTicks(); // get the current time in milliseconds

	bool running = true;
	SDL_Event event;

	while (running)
	{
		// -- Events --
		while (SDL_PollEvent(&event))
		{
			if (event.type == SDL_EVENT_QUIT)
			{
				running = false;
			}

			if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_ESCAPE)
			{
				running = false;
			}

			// Reset the game if it's over and the player presses 'R'
			if (gameOver && event.key.key == SDLK_R)
			{
				resetGame(player, lasers, aliens, score);
				gameOver = false;
			}
		}

		const bool* keys = SDL_GetKeyboardState(nullptr);
		if (!gameOver)
		{
			// -----------------------------------------------
			// Updating the Player and Firing
			// -----------------------------------------------
			// WASD movement
			if (keys[SDL_SCANCODE_W]) player.y -= PLAYER_SPEED; // move up
			if (keys[SDL_SCANCODE_S]) player.y += PLAYER_SPEED; // move down
			if (keys[SDL_SCANCODE_A]) player.x -= PLAYER_SPEED; // move left
			if (keys[SDL_SCANCODE_D]) player.x += PLAYER_SPEED; // move right

			// Clamp the player to the screen
			if(player.x < 0) player.x = 0;
			if (player.y < 0) player.y = 0;
			if(player.x + player.w > WINDOW_WIDTH) player.x = WINDOW_WIDTH - player.w;			
			if(player.y + player.h > WINDOW_HEIGHT) player.y = WINDOW_HEIGHT - player.h;
			
			// Fire on the rising edge of SPACE
			bool spaceDown = keys[SDL_SCANCODE_SPACE];
			if (spaceDown && !spaceWasDown)
			{
				// Fire a laser from the player's position
				for (int i = 0; i < MAX_LASERS; i++)
				{
					// Find the first inactive laser in the pool and activate it
					if (!lasers[i].active)
					{
						lasers[i].active = true;
						lasers[i].x = player.x + player.w; // start at the right edge of the player
						lasers[i].y = player.y + player.h * 0.5f; // start at the vertical center of the player
						break; // only fire one laser per key press
					}
				}
			}
			spaceWasDown = spaceDown; // update the previous state of the space key

			// -----------------------------------------------
			// Updating the Lasers
			// -----------------------------------------------
			// Move every active laser
			for (int i = 0; i < MAX_LASERS; i++)
			{
				if (!lasers[i].active) continue;

				// move the laser to the right
				lasers[i].x += LASER_SPEED; 

				// Deactivate the laser if it goes off the screen
				if (lasers[i].x > WINDOW_WIDTH) lasers[i].active = false;
			}

			// -----------------------------------------------
			// Spawning and Updating the Aliens
			// -----------------------------------------------
			// Each frame, try to top up the alien pool by spawning one
			// into the first inactive slot we can find. This will keep the number of aliens on screen at a maximum of MAX_ALIENS.
			for (int i = 0; i < MAX_ALIENS; i++)
			{
				// If we find an inactive alien, spawn it and break out of the loop
				if (!aliens[i].active)
				{
					spawnAlien(aliens[i]);
					break;
				}
			}

			// Move every active alien left across the screen
			for (int i = 0; i < MAX_ALIENS; i++)
			{
				if (!aliens[i].active) continue;
				
				// move the alien to the left
				aliens[i].x -= aliens[i].speed; 

				// deactivate if off screen
				if(aliens[i].x + aliens[i].w < 0) aliens[i].active = false; 
			}

			// -----------------------------------------------
			// Collision: Lasers vs Aliens
			// -----------------------------------------------
			// Check every active laser in the laser pool, against every active alien for collisions
			for (int i = 0; i < MAX_LASERS; i++)
			{
				if (!lasers[i].active) continue;

				float lw = 16.0f; // visible length of the laser beam
				float lh = 2.0f;  // visible height of the laser beam
				float lx = lasers[i].x - lw; // laser's x position is at the tip of the beam, so we need to offset it by its width
				float ly = lasers[i].y - 1.0f; // laser's y position is at the center of the beam, so we need to offset it by half its height

				// Check this laser against every alien in the alien pool for collisions
				for (int j = 0; j < MAX_ALIENS; ++j)
				{
					if (!aliens[j].active) continue;

					// Check for overlap between the laser and the alien
					if (rectsOverlap(lx, ly, lw, lh, 
						aliens[j].x, aliens[j].y, 
						aliens[j].w, aliens[j].h))
					{
						aliens[j].active = false; // deactivate the alien
						lasers[i].active = false; // deactivate the laser
						score += POINTS_PER_HIT; // increase the score
						break; // this laser is done; move to the next one
					}
				}
			}

			// -----------------------------------------------
			// Collision: Players vs Aliens
			// -----------------------------------------------
			// Check every active alien in the alien pool for collisions with the player
			for (int j = 0; j < MAX_ALIENS; j++)
			{
				if (!aliens[j].active) continue;

				// Check for overlap between the laser and the alien
				if (rectsOverlap(player.x, player.y, player.w, player.h,
					aliens[j].x, aliens[j].y,
					aliens[j].w, aliens[j].h))
				{
					// Collision detected: deactivate the alien and reduce player's lives
					aliens[j].active = false;
					player.lives -= 1; // lose a life

					// Check if the player has run out of lives
					if (player.lives <= 0)
					{
						gameOver = true;
						if (score > highScore)
						{
							highScore = score;
						}
					}
				}
			}
		} // end of !gameOver

		// -- Delta time --
		//Uint64 now = SDL_GetTicks();
		//float deltaTime = (now - lastTime) / 1000.0f; // seconds
		//lastTime = now;

		
		// -----------------------------------------------
		// Rendering
		// -----------------------------------------------
		// Background
		if (gameOver)
		{			
			// dark red background for game over
			SDL_SetRenderDrawColor(renderer, 60, 0, 0, 255); 
		}
		else 
		{
			// dark blue background for normal gameplay
			SDL_SetRenderDrawColor(renderer, 10, 10, 30, 255); 
		}		
		SDL_RenderClear(renderer);

		// Player - green (dimmed when game over)
		int green = gameOver ? 80 : 200;
		SDL_SetRenderDrawColor(renderer, 0, green, 0, 255);
		SDL_FRect playerRect = { player.x, player.y, player.w, player.h };
		SDL_RenderFillRect(renderer, &playerRect);

		// Lasers - bright green lines
		SDL_SetRenderDrawColor(renderer, 80, 255, 80, 255);
		for (int i = 0; i < MAX_LASERS; ++i)
		{
			// Only render active lasers
			if (!lasers[i].active) continue;
			
			// Draw a line representing the laser beam
			SDL_RenderLine(renderer,
				lasers[i].x - 16.0f, lasers[i].y,
				lasers[i].x, lasers[i].y);
		}

		// Aliens - red rectangles
		SDL_SetRenderDrawColor(renderer, 200, 60, 60, 255);
		for (int i = 0; i < MAX_ALIENS; ++i)
		{
			// Only render active aliens
			if (!aliens[i].active) continue;

			// Draw a rectangle representing the alien
			SDL_FRect alienRect = { aliens[i].x, aliens[i].y, aliens[i].w, aliens[i].h };
			SDL_RenderFillRect(renderer, &alienRect);
		}

		// Present the rendered frame
		SDL_RenderPresent(renderer);

		// Delay to cap the frame rate (approximately 60 FPS)
		SDL_Delay(16);
	} // end of main while loop

	SDL_Log("Game Over! Final Score: %d High Score: %d", score, highScore);

	SDL_DestroyRenderer(renderer);
	SDL_DestroyWindow(window);
	SDL_Quit();

	return 0;
}