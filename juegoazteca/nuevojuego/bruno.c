#include <SDL2/SDL.h>
#include <math.h>
#include <stdio.h>

#define SCREEN_WIDTH 800
#define SCREEN_HEIGHT 600
#define MAP_WIDTH 8
#define MAP_HEIGHT 8
#define TILE_SIZE 64

// Mapa del mundo (1 = pared, 0 = espacio vacío)
int worldMap[MAP_HEIGHT][MAP_WIDTH] = {
    {1,1,1,1,1,1,1,1},
    {1,0,0,0,0,0,0,1},
    {1,0,1,0,0,1,0,1},
    {1,0,0,0,0,0,0,1},
    {1,0,1,1,1,1,0,1},
    {1,0,0,0,0,0,0,1},
    {1,0,0,0,0,0,0,1},
    {1,1,1,1,1,1,1,1}
};

typedef struct {
    float x, y;        // Posición
    float angle;       // Ángulo de vista
    float speed;       // Velocidad de movimiento
} Player;

// Función para dibujar el cielo y suelo
void drawBackground(SDL_Renderer* renderer) {
    // Cielo (azul oscuro)
    SDL_SetRenderDrawColor(renderer, 50, 50, 100, 255);
    SDL_Rect sky = {0, 0, SCREEN_WIDTH, SCREEN_HEIGHT / 2};
    SDL_RenderFillRect(renderer, &sky);
    
    // Suelo (gris)
    SDL_SetRenderDrawColor(renderer, 80, 80, 80, 255);
    SDL_Rect floor = {0, SCREEN_HEIGHT / 2, SCREEN_WIDTH, SCREEN_HEIGHT / 2};
    SDL_RenderFillRect(renderer, &floor);
}

// Lanzar un rayo y calcular distancia a la pared
float castRay(Player* player, float rayAngle) {
    float rayX = player->x;
    float rayY = player->y;
    float rayDirX = cos(rayAngle);
    float rayDirY = sin(rayAngle);
    
    // Avanzar el rayo hasta que golpee una pared
    for (int i = 0; i < 400; i++) {
        rayX += rayDirX * 0.5f;
        rayY += rayDirY * 0.5f;
        
        int mapX = (int)(rayX / TILE_SIZE);
        int mapY = (int)(rayY / TILE_SIZE);
        
        if (mapX < 0 || mapX >= MAP_WIDTH || mapY < 0 || mapY >= MAP_HEIGHT) {
            return 400.0f;
        }
        
        if (worldMap[mapY][mapX] == 1) {
            float dx = rayX - player->x;
            float dy = rayY - player->y;
            return sqrt(dx * dx + dy * dy);
        }
    }
    return 400.0f;
}

// Renderizar la vista 3D con raycasting
void render3D(SDL_Renderer* renderer, Player* player) {
    drawBackground(renderer);
    
    float fov = 60.0f * (M_PI / 180.0f); // Campo de visión
    float halfFov = fov / 2.0f;
    
    // Lanzar un rayo por cada columna de píxeles
    for (int x = 0; x < SCREEN_WIDTH; x++) {
        float rayAngle = (player->angle - halfFov) + ((float)x / SCREEN_WIDTH) * fov;
        float distance = castRay(player, rayAngle);
        
        // Corregir distorsión de ojo de pez
        distance *= cos(rayAngle - player->angle);
        
        // Calcular altura de la pared en pantalla
        float wallHeight = (TILE_SIZE / distance) * 277.0f;
        
        // Calcular posición vertical
        int wallTop = (SCREEN_HEIGHT / 2) - (wallHeight / 2);
        int wallBottom = (SCREEN_HEIGHT / 2) + (wallHeight / 2);
        
        // Color de pared (más oscuro si está lejos)
        int brightness = 255 - (int)(distance * 0.5f);
        if (brightness < 0) brightness = 0;
        
        SDL_SetRenderDrawColor(renderer, brightness, brightness / 2, brightness / 4, 255);
        SDL_RenderDrawLine(renderer, x, wallTop, x, wallBottom);
    }
}

// Renderizar minimapa (vista superior)
void renderMinimap(SDL_Renderer* renderer, Player* player) {
    int miniSize = 8;
    int offsetX = 10;
    int offsetY = 10;
    
    // Dibujar el mapa
    for (int y = 0; y < MAP_HEIGHT; y++) {
        for (int x = 0; x < MAP_WIDTH; x++) {
            if (worldMap[y][x] == 1) {
                SDL_SetRenderDrawColor(renderer, 200, 200, 200, 255);
            } else {
                SDL_SetRenderDrawColor(renderer, 50, 50, 50, 255);
            }
            SDL_Rect tile = {
                offsetX + x * miniSize,
                offsetY + y * miniSize,
                miniSize,
                miniSize
            };
            SDL_RenderFillRect(renderer, &tile);
        }
    }
    
    // Dibujar jugador
    SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
    int playerX = offsetX + (int)(player->x / TILE_SIZE * miniSize);
    int playerY = offsetY + (int)(player->y / TILE_SIZE * miniSize);
    SDL_Rect playerRect = {playerX - 2, playerY - 2, 4, 4};
    SDL_RenderFillRect(renderer, &playerRect);
    
    // Dibujar dirección
    SDL_SetRenderDrawColor(renderer, 255, 0, 0, 255);
    int dirX = playerX + (int)(cos(player->angle) * 10);
    int dirY = playerY + (int)(sin(player->angle) * 10);
    SDL_RenderDrawLine(renderer, playerX, playerY, dirX, dirY);
}

int main(int argc, char* argv[]) {
    SDL_Init(SDL_INIT_VIDEO);
    
    SDL_Window* window = SDL_CreateWindow(
        "Motor Estilo Doom",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        SCREEN_WIDTH,
        SCREEN_HEIGHT,
        0
    );
    
    SDL_Renderer* renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED);
    
    // Inicializar jugador en el centro del mapa
    Player player = {
        .x = TILE_SIZE * 3.5f,
        .y = TILE_SIZE * 3.5f,
        .angle = 0.0f,
        .speed = 2.0f
    };
    
    int running = 1;
    SDL_Event event;
    const Uint8* keys = SDL_GetKeyboardState(NULL);
    
    Uint32 lastTime = SDL_GetTicks();
    
    while (running) {
        // Calcular delta time
        Uint32 currentTime = SDL_GetTicks();
        float deltaTime = (currentTime - lastTime) / 1000.0f;
        lastTime = currentTime;
        
        // Eventos
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = 0;
            }
        }
        
        // Controles
        if (keys[SDL_SCANCODE_W]) {
            float newX = player.x + cos(player.angle) * player.speed;
            float newY = player.y + sin(player.angle) * player.speed;
            int mapX = (int)(newX / TILE_SIZE);
            int mapY = (int)(newY / TILE_SIZE);
            if (worldMap[mapY][mapX] == 0) {
                player.x = newX;
                player.y = newY;
            }
        }
        if (keys[SDL_SCANCODE_S]) {
            float newX = player.x - cos(player.angle) * player.speed;
            float newY = player.y - sin(player.angle) * player.speed;
            int mapX = (int)(newX / TILE_SIZE);
            int mapY = (int)(newY / TILE_SIZE);
            if (worldMap[mapY][mapX] == 0) {
                player.x = newX;
                player.y = newY;
            }
        }
        if (keys[SDL_SCANCODE_A]) {
            player.angle -= 0.05f;
        }
        if (keys[SDL_SCANCODE_D]) {
            player.angle += 0.05f;
        }
        
        // Renderizar
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        
        render3D(renderer, &player);
        renderMinimap(renderer, &player);
        
        SDL_RenderPresent(renderer);
        
        SDL_Delay(16); // ~60 FPS
    }
    
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    
    return 0;
}