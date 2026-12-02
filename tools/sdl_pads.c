// Lists the joysticks SDL sees (name, GUID, whether it has a game controller mapping, axes, buttons, hats), then for
// a number of seconds prints every button, hat and axis change, so a pad without a mapping can have one written for
// recompcontrollerdb.txt. Built and run by tools\sdl_pads.ps1.
#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char** argv) {
    int seconds = argc > 1 ? atoi(argv[1]) : 0;
    const char* db = argc > 2 ? argv[2] : NULL;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_JOYSTICK | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        printf("SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    if (db != NULL) {
        printf("mappings added: %d\n", SDL_GameControllerAddMappingsFromFile(db));
    }
    SDL_PumpEvents();
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        SDL_Joystick* j = SDL_JoystickOpen(i);
        char guid[64];
        SDL_JoystickGetGUIDString(SDL_JoystickGetGUID(j), guid, sizeof(guid));
        printf("%d: \"%s\" guid %s vid %04x pid %04x gamecontroller %d axes %d buttons %d hats %d path %s\n", i,
               SDL_JoystickName(j), guid, SDL_JoystickGetVendor(j), SDL_JoystickGetProduct(j), SDL_IsGameController(i),
               SDL_JoystickNumAxes(j), SDL_JoystickNumButtons(j), SDL_JoystickNumHats(j), SDL_JoystickPath(j));
    }
    fflush(stdout);
    Uint32 end = SDL_GetTicks() + seconds * 1000;
    while (SDL_GetTicks() < end) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_JOYBUTTONDOWN) {
                printf("pad %d button %d\n", e.jbutton.which, e.jbutton.button);
            } else if (e.type == SDL_JOYHATMOTION && e.jhat.value != 0) {
                printf("pad %d hat %d value %d\n", e.jhat.which, e.jhat.hat, e.jhat.value);
            } else if (e.type == SDL_JOYAXISMOTION && (e.jaxis.value > 20000 || e.jaxis.value < -20000)) {
                printf("pad %d axis %d %s\n", e.jaxis.which, e.jaxis.axis, e.jaxis.value > 0 ? "+" : "-");
            } else if (e.type == SDL_JOYDEVICEADDED) {
                SDL_JoystickOpen(e.jdevice.which);
            }
            fflush(stdout);
        }
        SDL_Delay(10);
    }
    SDL_Quit();
    return 0;
}
