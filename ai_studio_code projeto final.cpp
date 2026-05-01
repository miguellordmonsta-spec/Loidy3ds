#include <SDL2/SDL.h>
#include <vector>
#include <iostream>
#include <string>
#include <cstdint>

// --- CONFIGURAÇÕES DO SISTEMA ---
#define TARGET_FPS 30
#define FRAME_TIME (1000 / TARGET_FPS)
#define MEM_SIZE 0x08000000 // 128MB RAM
#define VRAM_TOP_ADDR 0x04000000
#define VRAM_BOT_ADDR 0x04050000
#define HID_ADDR      0x10000000

// --- MEMÓRIA E BARRAMENTO (BUS) ---
class MemoryBus {
public:
    std::vector<uint8_t> memory;
    MemoryBus() { memory.resize(MEM_SIZE, 0); }

    void write32(uint32_t addr, uint32_t val) {
        if (addr < MEM_SIZE - 4) *((uint32_t*)&memory[addr]) = val;
    }

    uint32_t read32(uint32_t addr) {
        if (addr < MEM_SIZE - 4) return *((uint32_t*)&memory[addr]);
        return 0;
    }
};

// --- CPU (INTERPRETADOR ARMv7 SIMPLIFICADO) ---
class LoidyCPU {
public:
    uint32_t registers[16] = {0};
    uint32_t pc = 0x00000000;
    bool halted = false;

    void step(MemoryBus& bus) {
        if (halted) return;

        // FETCH: Busca instrução (Simulação de OpCodes)
        uint32_t instr = bus.read32(pc);

        // DECODE & EXECUTE (Exemplos de Operações)
        // No mundo real, aqui teríamos o switch case de OpCodes ARM
        // Simulação de escrita na VRAM para teste visual:
        uint32_t color = (rand() % 0xFFFFFF); 
        bus.write32(VRAM_TOP_ADDR + (rand() % 40000), color);

        pc += 4;
        if (pc >= MEM_SIZE) pc = 0;
    }
};

// --- MOTOR GRÁFICO E INTERFACE ---
class Loidy3DS {
private:
    SDL_Window* window;
    SDL_Renderer* renderer;
    SDL_Texture* topTex;
    SDL_Texture* botTex;
    MemoryBus bus;
    LoidyCPU cpu;
    bool running = true;

    struct Button { SDL_Rect rect; uint32_t mask; const char* name; bool pressed; };
    std::vector<Button> buttons;

public:
    void init() {
        SDL_Init(SDL_INIT_VIDEO);
        SDL_DisplayMode dm;
        SDL_GetCurrentDisplayMode(0, &dm);

        window = SDL_CreateWindow("Loidy3DS Final", 0, 0, dm.w, dm.h, SDL_WINDOW_FULLSCREEN);
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);

        // Texturas nativas 3DS (Top: 400x240, Bottom: 320x240)
        topTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 400, 240);
        botTex = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA8888, SDL_TEXTUREACCESS_STREAMING, 320, 240);

        // Configuração de Botões Virtuais
        int s = dm.w / 7;
        buttons = {
            {{dm.w - s*2, dm.h - s*2, s, s}, 0x1, "A", false},
            {{dm.w - s*3, dm.h - s, s, s}, 0x2, "B", false},
            {{s, dm.h - s*2, s, s}, 0x4, "UP", false},
            {{s, dm.h - s, s, s}, 0x8, "DN", false}
        };
    }

    void handleInput() {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = false;
            
            if (e.type == SDL_FINGERDOWN || e.type == SDL_FINGERUP || e.type == SDL_FINGERMOTION) {
                float fx = e.tfinger.x * 1080; // Normalização base
                float fy = e.tfinger.y * 1920; 
                // SDL usa 0.0 a 1.0, convertemos para pixels da janela:
                int px = e.tfinger.x * (float)SDL_GetWindowSurface(window)->w;
                int py = e.tfinger.y * (float)SDL_GetWindowSurface(window)->h;

                uint32_t currentHID = 0;
                for (auto& b : buttons) {
                    if (px >= b.rect.x && px <= b.rect.x + b.rect.w && py >= b.rect.y && py <= b.rect.y + b.rect.h) {
                        b.pressed = (e.type != SDL_FINGERUP);
                    }
                    if (b.pressed) currentHID |= b.mask;
                }
                bus.write32(HID_ADDR, currentHID); // Atualiza memória de input
            }
        }
    }

    void update() {
        // Executa 1000 ciclos de CPU por frame (Speed Hack)
        for(int i=0; i<1000; i++) cpu.step(bus);
    }

    void render() {
        SDL_SetRenderDrawColor(renderer, 20, 20, 20, 255);
        SDL_RenderClear(renderer);

        // Atualiza Textura Superior com dados da VRAM
        SDL_UpdateTexture(topTex, NULL, &bus.memory[VRAM_TOP_ADDR], 400 * 4);
        SDL_UpdateTexture(botTex, NULL, &bus.memory[VRAM_BOT_ADDR], 320 * 4);

        // Desenha as telas
        SDL_DisplayMode dm; SDL_GetCurrentDisplayMode(0, &dm);
        SDL_Rect topRect = {0, 0, dm.w, (int)(dm.h * 0.45)};
        SDL_Rect botRect = {(dm.w-s(dm.w,0.7))/2, (int)(dm.h * 0.47), (int)(dm.w*0.7), (int)(dm.h*0.35)};
        
        SDL_RenderCopy(renderer, topTex, NULL, &topRect);
        SDL_RenderCopy(renderer, botTex, NULL, &botRect);

        // Desenha Botões
        for (auto& b : buttons) {
            SDL_SetRenderDrawColor(renderer, b.pressed ? 255 : 150, 150, 150, 150);
            SDL_RenderFillRect(renderer, &b.rect);
        }

        SDL_RenderPresent(renderer);
    }

    int s(int total, float p) { return (int)(total * p); }

    void run() {
        while (running) {
            uint32_t start = SDL_GetTicks();
            handleInput();
            update();
            render();
            uint32_t diff = SDL_GetTicks() - start;
            if (diff < FRAME_TIME) SDL_Delay(FRAME_TIME - diff);
        }
    }

    void cleanup() {
        SDL_DestroyTexture(topTex);
        SDL_DestroyTexture(botTex);
        SDL_DestroyRenderer(renderer);
        SDL_DestroyWindow(window);
        SDL_Quit();
    }
};

// --- PONTO DE ENTRADA ---
int main(int argc, char* argv[]) {
    Loidy3DS emu;
    emu.init();
    emu.run();
    emu.cleanup();
    return 0;
}