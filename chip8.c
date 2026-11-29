#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>

#include "SDL.h"

// SDL Container Object
typedef struct
{
    SDL_Window *window;
    SDL_Renderer *renderer;
} sdl_t;

// Emulater Configuration
typedef struct
{
    uint32_t window_width;  // SDL Window Width
    uint32_t window_height; // SDL Window Height
    uint32_t fg_color;      // Foreground Color RGBA8888
    uint32_t bg_color;      // Background Color RGBA8888
    uint32_t scale_factor;  // Amount to scale CHIP8 pixel by

} config_t;

// Emulator States
typedef enum
{
    QUIT,
    RUNNING,
    PAUSED,
} emulator_state_t;

// CHIP8 Machine Object
typedef struct
{
    emulator_state_t state;
} chip8_t;


// Setup Emulator Configuration from Passed in Arguements
bool set_config_from_args(config_t *config, int argc, char *argv[])
{
    // Set Defaults
    *config = (config_t)
    {
        .window_width = 64,     // CHIP8 Resolution
        .window_height = 32,    // CHIP8 Resolution
        .fg_color = 0xFFFFFFFF, // CHIP8 WHITE
        .bg_color = 0xFFFF00FF, // CHIP8 BLACK
        .scale_factor = 20,     // Window is x20 larger
    };
    
    // Override Defaults
    for (int i = 1; i < argc; i++)
    {
        (void)argv[i];
    }

    return true;
}

bool init_chip8(chip8_t *chip8)
{
    chip8->state = RUNNING; // Default machine state
    return true;
}


bool init_sdl(sdl_t *sdl, const config_t config)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0)
    {
        SDL_Log("Unable to initialize SDL: %s\n", SDL_GetError());
        return false;
    }

    sdl->window = SDL_CreateWindow("CHIP-8 Emulator", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, config.window_width * config.scale_factor, config.window_height * config.scale_factor, 0);

    if (!sdl->window)
    {
        SDL_Log("Unable to create window: %s", SDL_GetError());
        return false;
    }

    sdl->renderer = SDL_CreateRenderer(sdl->window, -1, SDL_RENDERER_ACCELERATED);
    if (!sdl->renderer)
    {
        SDL_Log("Unabled to create renderer: %s", SDL_GetError());
        return false;
    }

    return true;    // Success
}


void final_cleanup(const sdl_t sdl)
{
    SDL_DestroyRenderer(sdl.renderer);
    SDL_DestroyWindow(sdl.window);
    SDL_Quit();
}


// Clear Screen / SDL Window
void clear_screen(const sdl_t sdl, const config_t config)
{
    const uint8_t r = (config.bg_color >> 24) & 0xFF;
    const uint8_t g = (config.bg_color >> 16) & 0xFF;
    const uint8_t b = (config.bg_color >>  8) & 0xFF;
    const uint8_t a = (config.bg_color >>  0) & 0xFF;

    SDL_SetRenderDrawColor(sdl.renderer, r, g, b, a);
    SDL_RenderClear(sdl.renderer);
}


// Update Window with Changes
void update_screen(const sdl_t sdl)
{
    SDL_RenderPresent(sdl.renderer);
}


void handle_input(chip8_t *chip8)
{
    SDL_Event event;

    while(SDL_PollEvent(&event)) {
        switch (event.type) {
            case SDL_QUIT:
                // Exit Window: End Program
                chip8->state = QUIT;
                return;
            
            case SDL_KEYDOWN:
                switch (event.key.keysym.sym){
                    case SDLK_ESCAPE:
                        // Press Escape: End Program
                        chip8->state = QUIT;
                        return;
                    
                    default:
                        break;
                }
                break;

            case SDL_KEYUP:
                break;
            
            default:
                break;
        }
    }
}


// Main Squeeze
int main(int argc, char *argv[])
{
    // Initalize Emulator Config
    config_t config = {0};
    if (!set_config_from_args(&config, argc, argv)) exit(EXIT_FAILURE);

    // Initialize SDL
    sdl_t sdl = {0};
    if (!init_sdl(&sdl, config)) exit(EXIT_FAILURE);

    // Initialize CHIP8 Machine
    chip8_t chip8 = {0};
    if (!init_chip8(&chip8)) exit(EXIT_FAILURE);

    // Inital Screen Clear
    clear_screen(sdl, config);

    // Main Emulator Loop
    while(chip8.state != QUIT)
    {
        // Handle User Input
        handle_input(&chip8);
        // if (chip8.state == PAUSED) continue;

        // GetTime()
        // Emulate CHIP8 Instructions
        // Get Time Elapsed since last GetTime()
        // Delay for approx. 60hz/fps (16.67ms)
        SDL_Delay(16);

        // Update Window
        clear_screen(sdl, config);
        update_screen(sdl);
    }

    // Finalize Cleanup
    final_cleanup(sdl);

    exit(EXIT_SUCCESS);
}