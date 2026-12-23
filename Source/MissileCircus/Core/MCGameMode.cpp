#include "Core/MCGameMode.h"
#include "Core/MCController.h"

AMissileCircusGameMode::AMissileCircusGameMode() { DefaultPawnClass = nullptr; HUDClass = nullptr; SpectatorClass = nullptr; PlayerControllerClass = AMCController::StaticClass(); }
