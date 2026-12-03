#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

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

// CHIP8 Instruction Format
typedef struct {
    uint16_t opcode;
    uint16_t NNN;       // 12 bit Address/Constant
    uint8_t NN;         // 8 bit constant
    uint8_t N;          // 4 bit constant
    uint8_t X;          // 4 bit register identifier
    uint8_t Y;          // 4 bit register identifier
} instruction_t;

// CHIP8 Machine Object
typedef struct
{
    emulator_state_t state;
    uint8_t ram[4096];
    bool display[64*32];        // Original CHIP8 Resolution
    uint16_t stack[12];         // Subroutine Stack
    uint16_t *stack_ptr;
    uint8_t V[16];              // Data Registers V0-VF
    uint16_t I;                 // Index Register
    uint16_t PC;                // Program Counter
    uint8_t delay_timer;        // Decrements at 60hz when >0
    uint8_t sound_timer;        // Decrements at 60hz and plays tone when >0
    bool keypad[16];            // Hexadecimal keypad 0x0 - 0xF
    const char *rom_name;       // Currently running ROM
    instruction_t inst;         // Currently executing instruction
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
        .bg_color = 0x00000000, // CHIP8 BLACK
        .scale_factor = 20,     // Window is x20 larger
    };
    
    // Override Defaults
    for (int i = 1; i < argc; i++)
    {
        (void)argv[i];
    }

    return true;
}

bool init_chip8(chip8_t *chip8, const char rom_name[])
{
    const uint32_t entry_point = 0x200;     // CHIP8 ROMs will be loaded to 0x200
    const uint8_t font[] = {
            0xF0, 0x90, 0x90, 0x90, 0xF0,   // 0   
            0x20, 0x60, 0x20, 0x20, 0x70,   // 1  
            0xF0, 0x10, 0xF0, 0x80, 0xF0,   // 2 
            0xF0, 0x10, 0xF0, 0x10, 0xF0,   // 3
            0x90, 0x90, 0xF0, 0x10, 0x10,   // 4    
            0xF0, 0x80, 0xF0, 0x10, 0xF0,   // 5
            0xF0, 0x80, 0xF0, 0x90, 0xF0,   // 6
            0xF0, 0x10, 0x20, 0x40, 0x40,   // 7
            0xF0, 0x90, 0xF0, 0x90, 0xF0,   // 8
            0xF0, 0x90, 0xF0, 0x10, 0xF0,   // 9
            0xF0, 0x90, 0xF0, 0x90, 0x90,   // A
            0xE0, 0x90, 0xE0, 0x90, 0xE0,   // B
            0xF0, 0x80, 0x80, 0x80, 0xF0,   // C
            0xE0, 0x90, 0x90, 0x90, 0xE0,   // D
            0xF0, 0x80, 0xF0, 0x80, 0xF0,   // E
            0xF0, 0x80, 0xF0, 0x80, 0x80,   // F
        };

    // Load Font
    memcpy(&chip8->ram[0], font, sizeof(font));

    // Open ROM File
    FILE *rom = fopen(rom_name, "rb");
    if (!rom)
    {
        SDL_Log("Rom File %s is invalid or does not exist\n", rom_name);
        return false;
    }

    // Get/Check ROM Size
    fseek(rom, 0, SEEK_END);
    const size_t rom_size = ftell(rom);
    const size_t max_size = sizeof chip8->ram - entry_point;
    rewind(rom); 

    if (rom_size > max_size)
    {
        SDL_Log("Rom File %s is too big! ROM size %lu, Max size allowed: %lu\n",
                rom_name, (unsigned long)rom_size, (unsigned long)max_size);
        return false;
    }

    if (fread(&chip8->ram[entry_point], rom_size, 1, rom) != 1)
    {
        SDL_Log("Could not read Rom File %s into CHIP8 memory\n", rom_name);
        return false;
    }

    fclose(rom);

    // Set CHIP8 Machine Defaults
    chip8->state = RUNNING;     // Default machine state
    chip8->PC = entry_point;    // Start program counter at ROM entry point
    chip8->rom_name = rom_name;
    chip8->stack_ptr = &chip8->stack[0];

    return true;
}


bool init_sdl(sdl_t *sdl, const config_t *config)
{
    SDL_SetHint(SDL_HINT_WINDOWS_DPI_AWARENESS, "permonitorv2");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO | SDL_INIT_TIMER) != 0)
    {
        SDL_Log("Unable to initialize SDL: %s\n", SDL_GetError());
        return false;
    }

    sdl->window = SDL_CreateWindow("CHIP8 Emulator", SDL_WINDOWPOS_CENTERED, 
                                   SDL_WINDOWPOS_CENTERED, 
                                   config->window_width * config->scale_factor, 
                                   config->window_height * config->scale_factor, 
                                   SDL_WINDOW_ALLOW_HIGHDPI);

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
    SDL_RenderSetLogicalSize(sdl->renderer,
                         config->window_width * config->scale_factor,
                         config->window_height * config->scale_factor);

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
void update_screen(const sdl_t sdl, const config_t config, const chip8_t chip8)
{
    SDL_Rect rect = {.x = 0, .y = 0, .w = config.scale_factor, .h = config.scale_factor};

    // Grab bg color values to draw outlines
    const uint8_t bg_r = (config.bg_color >> 24) & 0xFF;
    const uint8_t bg_g = (config.bg_color >> 16) & 0xFF;
    const uint8_t bg_b = (config.bg_color >>  8) & 0xFF;
    const uint8_t bg_a = (config.bg_color >>  0) & 0xFF;

    // Grab color values to draw
    const uint8_t fg_r = (config.fg_color >> 24) & 0xFF;
    const uint8_t fg_g = (config.fg_color >> 16) & 0xFF;
    const uint8_t fg_b = (config.fg_color >>  8) & 0xFF;
    const uint8_t fg_a = (config.fg_color >>  0) & 0xFF;

    // Loop through display pixels, draw a rectange per pixel to the SDL window
    for (uint32_t i = 0; i < sizeof chip8.display; i++)
    {
        //Translate 1D index i value to 2D X/Y coordinates
        rect.x = (i % config.window_width) * config.scale_factor;
        rect.y = (i / config.window_width) * config.scale_factor;

        if (chip8.display[i]){
            // If Pixel is on, draw foreground color
            SDL_SetRenderDrawColor(sdl.renderer, fg_r, fg_g, fg_b, fg_a);
            SDL_RenderFillRect(sdl.renderer, &rect);
        } else {
            // Pixel is off, draw background color
            SDL_SetRenderDrawColor(sdl.renderer, bg_r, bg_g, bg_b, bg_a);
            SDL_RenderFillRect(sdl.renderer, &rect);
        }
    }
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
                    case SDLK_SPACE:
                        // Space Bar
                        if (chip8->state == RUNNING){
                            chip8->state = PAUSED;  // Pause
                            puts("=== PAUSED ===");
                        } else {
                            chip8->state = RUNNING; // Resume
                            puts("=== RESUMED ===");
                        }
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

#ifdef DEBUG
void print_debug_info(chip8_t *chip8) {
    printf("Address: 0x%04X, Opcode: 0x%04X, Desc: ", chip8->PC-2, chip8->inst.opcode);
    switch ((chip8->inst.opcode >> 12) & 0x0F)
    {
        case 0x00:
            if (chip8->inst.NN == 0xE0){
                // 0x00E0: Clear Screen
                printf("Clear screen\n");
                //memset(&chip8->display[0], false, sizeof(chip8->display));
            } else if (chip8->inst.NN == 0xEE) {
                // 0x00EE: Return from subroutine
                // Set program counte to last address from subroutine stack ("pop" it off the stack)
                // The next opcode will be gotten from that address
                printf("Return from subroutine to address 0x%04X\n", *(chip8->stack_ptr-1));
                //chip8->PC = *--chip8->stack_ptr;
            } else {
                printf("Unimplemented Opcode\n");
            }
            break;
        
        case 0x01:
            // 0x1NNN: Jump to address NNN
            printf("Jump to address NNN (0x%04X)\n",
                   chip8->inst.NNN);   
            break;
        
        case 0x02:
            // 0x2NNN: Call subroutine at NNN
            // Store current address to return to on subroutine stack ("Push" it on the stack)
            // Set Program counter to subroutine address so that the next opcode is gotten from there
            
            //*chip8->stack_ptr = chip8->PC;  
            //chip8->PC = chip8->inst.NNN;
            break;
        
        case 0x06:
            // 0x6XNN: Set register VX to NN
            // V[X] == NN
            printf("Set register V%X to NN (0x%02X)\n", chip8->inst.X, chip8->inst.NN);
            break;
        
        case 0x07:
            // 0x7XNN: Set register VX += NN
            printf("Set register V%X (0x%02X) += NN (0x%02X). Result: 0x%02X\n",
                   chip8->inst.X, chip8->V[chip8->inst.X], chip8->inst.NN,
                   chip8->V[chip8->inst.X] + chip8->inst.NN);
            break;
        
        case 0x0A:
            // 0xANNN: Set Index register I to NNN
            printf("Set I to NNN (0x%04X)\n", chip8->inst.NNN);
            break;

        case 0x0D: {
            // 0xDXYN: Draw N-height Sprite at coords X,Y; Read from memory location I;
            // Screen pixels are XOR'd with sprite bits,
            // VF (Carry flag) is set if any screen pixels are set off; This is useful for collision detection or other reasons
            printf("Draw N (%u) height sprite at coords V%X (0x%02X), V%X (0x%02X) "
                   "from memory location I (0x%04X). Set VF = 1 if any pixels are turned off.\n",
                   chip8->inst.N, chip8->inst.X, chip8->V[chip8->inst.X], chip8->inst.Y,
                   chip8->V[chip8->inst.Y], chip8->I);
            break;
            }

        default:
            printf("Unimplemented Opcode\n");
            break; // Unimplemented or invalid opcode
    
        break;
    }
}
#endif

// Emulate 1 CHIP8 Instruction
void emulate_instruction(chip8_t *chip8, const config_t config)
{
    // Get next opcode from ram 
    chip8->inst.opcode = (chip8->ram[chip8->PC] << 8) | chip8->ram[chip8->PC+1];
    chip8->PC += 2; // Pre-increment program counter for next opcode

    // Fill out current instruction format
    chip8->inst.NNN = chip8->inst.opcode & 0x0FFF;
    chip8->inst.NN = chip8->inst.opcode & 0x0FF;
    chip8->inst.N = chip8->inst.opcode & 0x0F;
    chip8->inst.X = (chip8->inst.opcode >> 8) & 0x0F;
    chip8->inst.Y = (chip8->inst.opcode >> 4) & 0x0F;

#ifdef DEBUG
    print_debug_info(chip8);
#endif

    // Emulate opcode
    switch ((chip8->inst.opcode >> 12) & 0x0F)
    {
        case 0x00:
            if (chip8->inst.NN == 0xE0){
                // 0x00E0: Clear Screen
                memset(&chip8->display[0], false, sizeof chip8->display);
            } else if (chip8->inst.NN == 0xEE) {
                // 0x00EE: Return from subroutine
                // Set program counte to last address from subroutine stack ("pop" it off the stack)
                // The next opcode will be gotten from that address
                chip8->PC = *--chip8->stack_ptr;
            }
            break;

        case 0x01:
            // 0x1NNN: Jump to address NNN
            chip8->PC = chip8->inst.NNN;    // Set program counter so that next opcode is from NNN
            break;

        case 0x02:
            // 0x2NNN: Call subroutine at NNN
            // Store current address to return to on subroutine stack ("Push" it on the stack)
            // Set Program counter to subroutine address so that the next opcode is gotten from there
            *chip8->stack_ptr++ = chip8->PC;  
            chip8->PC = chip8->inst.NNN;
            break;
        
        case 0x06:
            // 0x6XNN: Set register VX to NN
            // V[X] == NN
            chip8->V[chip8->inst.X] = chip8->inst.NN;
            break;

        case 0x07:
            // 0x7XNN: Set register VX += NN
            chip8->V[chip8->inst.X] += chip8->inst.NN;
            break;
        
        case 0x0A:
            // 0xANNN: Set Index register I to NNN
            chip8->I = chip8->inst.NNN;
            break;
        
        case 0x0D: {
            // 0xDXYN: Draw N-height Sprite at coords X,Y; Read from memory location I;
            // Screen pixels are XOR'd with sprite bits,
            // VF (Carry flag) is set if any screen pixels are set off; This is useful for collision detection or other reasons
            uint8_t X_coord = chip8->V[chip8->inst.X] % config.window_width;
            uint8_t Y_coord = chip8->V[chip8->inst.Y] % config.window_height;
            const uint8_t orig_X = X_coord; // Original X Value

            chip8->V[0xF] = 0;  // Initalize carry flag to 0
            
            // Loop over all N rows of the sprite
            for (uint8_t i = 0; i < chip8->inst.N; i++)
            {
                // Get next byte/row of sprite data
                const uint8_t sprite_data = chip8->ram[chip8->I + i];
                X_coord = orig_X; // Reset X for next Row to draw
                
                for (int8_t j = 7; j >= 0; j--)
                {
                    // If sprite pixel/bit is on and display pixel is on, set carry flag
                    bool *pixel = &chip8->display[Y_coord*config.window_width + X_coord];
                    const bool sprite_bit = sprite_data & (1 << j);

                    if (sprite_bit && *pixel)
                    {
                        chip8->V[0xF] = 1; // Set
                    }

                    // XOR display pixel with sprite pixel/bit to set it on or off
                    *pixel ^= sprite_bit;

                    // Stop Drawing if hit right edge of screen
                    if (++X_coord >= config.window_width) break;
                }

                // Stop drawing entire sprite if hit bottom edge of screen
                if (++Y_coord >= config.window_height) break;
            }
            break;
        }
        
        default:
            break; // Unimplemented or invalid opcode
    } 
}


// Main Squeeze
int main(int argc, char *argv[])
{
    // Default Usage Message for args
    if (argc < 2)
    {
        fprintf(stderr, "Usage: %s <rom_name>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    // Initalize Emulator Config
    config_t config = {0};
    if (!set_config_from_args(&config, argc, argv)) exit(EXIT_FAILURE);

    // Initialize SDL
    sdl_t sdl = {0};
    if (!init_sdl(&sdl, &config)) exit(EXIT_FAILURE);

    // Initialize CHIP8 Machine
    chip8_t chip8 = {0};
    const char *rom_name = argv[1];
    if (!init_chip8(&chip8, rom_name)) exit(EXIT_FAILURE);

    // Inital Screen Clear
    clear_screen(sdl, config);

    // Main Emulator Loop
    while(chip8.state != QUIT)
    {
        // Handle User Input
        handle_input(&chip8);
        if (chip8.state == PAUSED) continue;

        // GetTime()

        // Emulate CHIP8 Instructions
        emulate_instruction(&chip8, config);

        // Get Time Elapsed since last GetTime()
        // Delay for approx. 60hz/fps (16.67ms)
        SDL_Delay(16);

        // Update Window
        //clear_screen(sdl, config);
        update_screen(sdl, config, chip8);
    }

    // Finalize Cleanup
    final_cleanup(sdl);

    exit(EXIT_SUCCESS);
}
