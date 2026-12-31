#include "../Globals.cpp"
#include <SDL3/SDL.h>
#include <algorithm>
#include <fstream>
#include <sstream>

#include "Controller.hpp"
#include "ControllerBindings.cpp"
#include "../Client/Client.hpp"

using ControllerBindings::Binding;
using ControllerBindings::s_bindings;

// ==========================================================
// Global State
// ==========================================================

ControllerState g_Controller;
TouchpadConfig g_TouchpadConfig;

// ==========================================================
// Constants
// ==========================================================

static constexpr Sint16 STICK_DEADZONE = 16384;
static constexpr Sint16 TRIGGER_THRESHOLD = 8000;
static constexpr ULONGLONG MENU_REPEAT_DELAY = 500;
static constexpr ULONGLONG MENU_REPEAT_RATE = 100;

// ==========================================================
// Static State - Controller
// ==========================================================

static SDL_Gamepad* s_pGamepad = nullptr;
static GamepadCapabilities s_capabilities;
static bool s_rumbleEnabled = true;

// ==========================================================
// Static State - Frame Timing
// ==========================================================

struct FrameTiming
{
    LARGE_INTEGER lastFrameTime = {};
    LARGE_INTEGER frequency = {};
    float deltaTime = 0.0f;
};

static FrameTiming s_frameTiming;

// ==========================================================
// Static State - Gyro
// ==========================================================

static GyroState s_gyroState;

struct GyroConfig
{
    bool isEnabled = true;
    float sensitivity = 1.0f;
    float smoothing = 0.016f;
    bool invertY = false;
};

struct GyroProcessingState
{
    float smoothedYaw = 0.0f;
    float smoothedPitch = 0.0f;
    LARGE_INTEGER lastFrameTime = {};
    LARGE_INTEGER frequency = {};
    bool isInitialized = false;
};

struct GyroAutoOffset
{
    float offsetX = 0.0f;
    float offsetY = 0.0f;
    float offsetZ = 0.0f;

    static constexpr int BUFFER_SIZE = 256;
    float bufferX[BUFFER_SIZE] = {};
    float bufferY[BUFFER_SIZE] = {};
    float bufferZ[BUFFER_SIZE] = {};
    float bufferDt[BUFFER_SIZE] = {};
    int bufferIndex = 0;
    int sampleCount = 0;

    double sumDt = 0.0;
    float resyncAccumulator = 0.0f;
    float pendingDt = 0.0f;

    float stillnessTimer = 0.0f;
    bool hasInitialCalibration = false;

    float startGravX = 0.0f;
    float startGravY = 0.0f;
    float startGravZ = 0.0f;
    bool hasStartGrav = false;
    float maxGravAngleDuringWindow = 0.0f;

    float smAccelX = 0.0f;
    float smAccelY = 0.0f;
    float smAccelZ = 0.0f;
    bool hasSmoothedAccel = false;

    float stabilityCooldownTimer = 0.0f;
    bool isSurfaceMode = false;
};

struct GyroSamples
{
    float sumX = 0.0f;
    float sumY = 0.0f;
    float sumZ = 0.0f;
    int count = 0;

    float averageX = 0.0f;
    float averageY = 0.0f;
    float averageZ = 0.0f;
    bool hasAverage = false;
};

static GyroConfig s_gyroConfig;
static GyroProcessingState s_gyroProcessing;
static GyroAutoOffset s_gyroOffset;
static GyroSamples s_gyroSamples;

static bool s_gyroCalibrationPersistenceEnabled = true;
static bool s_gyroCalibrationSavedThisSession = false;
static std::string s_currentControllerSerial;

// ==========================================================
// Static State - Touchpad
// ==========================================================

struct TouchpadState
{
    int finger = -1;
    float lastX = 0.0f;
    float lastY = 0.0f;
    float moveX = 0.0f;
    float moveY = 0.0f;
};

static constexpr int MAX_TOUCHPADS = 2;
static constexpr int MAX_FINGERS = 2;

static TouchpadState s_touchpads[MAX_TOUCHPADS];
static bool s_isTouchpadPressed = false;

// ==========================================================
// Static State - Input
// ==========================================================

enum class InputMode
{
    None,
    Game,
    Menu,
    MessageBox
};

static constexpr int INPUT_STICK_UP = INPUT_RIGHT_TRIGGER + 1;
static_assert(INPUT_STICK_UP + 4 <= 32);

static InputMode s_inputMode = InputMode::None;
static Uint32 s_inputs = 0;
static Uint32 s_ignoredInputs = 0;

// ==========================================================
// Button Names
// ==========================================================

struct ButtonNames
{
    const wchar_t* shortName;
    const wchar_t* longName;
};

using ButtonNameSet = std::array<ButtonNames, INPUT_RIGHT_TRIGGER + 1>;

static const ButtonNameSet s_xboxNames = []()
{
    ButtonNameSet set = {};
    set[SDL_GAMEPAD_BUTTON_SOUTH] = { L"A", L"A Button" };
    set[SDL_GAMEPAD_BUTTON_EAST] = { L"B", L"B Button" };
    set[SDL_GAMEPAD_BUTTON_WEST] = { L"X", L"X Button" };
    set[SDL_GAMEPAD_BUTTON_NORTH] = { L"Y", L"Y Button" };
    set[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = { L"LB", L"Left Bumper" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = { L"RB", L"Right Bumper" };
    set[SDL_GAMEPAD_BUTTON_LEFT_STICK] = { L"LS", L"Left Stick" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_STICK] = { L"RS", L"Right Stick" };
    set[SDL_GAMEPAD_BUTTON_BACK] = { L"Back", L"Back Button" };
    set[SDL_GAMEPAD_BUTTON_START] = { L"Start", L"Start Button" };
    set[SDL_GAMEPAD_BUTTON_DPAD_UP] = { L"D-Up", L"D-Pad Up" };
    set[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = { L"D-Down", L"D-Pad Down" };
    set[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = { L"D-Left", L"D-Pad Left" };
    set[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = { L"D-Right", L"D-Pad Right" };
    set[SDL_GAMEPAD_BUTTON_MISC1] = { L"Share", L"Share Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1] = { L"P1", L"Paddle 1" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE1] = { L"P3", L"Paddle 3" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2] = { L"P2", L"Paddle 2" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE2] = { L"P4", L"Paddle 4" };
    set[INPUT_LEFT_TRIGGER] = { L"LT", L"Left Trigger" };
    set[INPUT_RIGHT_TRIGGER] = { L"RT", L"Right Trigger" };
    return set;
}();

static const ButtonNameSet s_playstationNames = []()
{
    ButtonNameSet set = {};
    set[SDL_GAMEPAD_BUTTON_SOUTH] = { L"Cross", L"Cross Button" };
    set[SDL_GAMEPAD_BUTTON_EAST] = { L"Circle", L"Circle Button" };
    set[SDL_GAMEPAD_BUTTON_WEST] = { L"Square", L"Square Button" };
    set[SDL_GAMEPAD_BUTTON_NORTH] = { L"Triangle", L"Triangle Button" };
    set[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = { L"L1", L"L1 Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = { L"R1", L"R1 Button" };
    set[SDL_GAMEPAD_BUTTON_LEFT_STICK] = { L"L3", L"L3 Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_STICK] = { L"R3", L"R3 Button" };
    set[SDL_GAMEPAD_BUTTON_BACK] = { L"Share", L"Share Button" };
    set[SDL_GAMEPAD_BUTTON_START] = { L"Options", L"Options Button" };
    set[SDL_GAMEPAD_BUTTON_DPAD_UP] = { L"D-Up", L"D-Pad Up" };
    set[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = { L"D-Down", L"D-Pad Down" };
    set[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = { L"D-Left", L"D-Pad Left" };
    set[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = { L"D-Right", L"D-Pad Right" };
    set[SDL_GAMEPAD_BUTTON_MISC1] = { L"Mic", L"Microphone Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1] = { L"P1", L"Paddle 1" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE1] = { L"P3", L"Paddle 3" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2] = { L"P2", L"Paddle 2" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE2] = { L"P4", L"Paddle 4" };
    set[INPUT_LEFT_TRIGGER] = { L"L2", L"L2 Trigger" };
    set[INPUT_RIGHT_TRIGGER] = { L"R2", L"R2 Trigger" };
    return set;
}();

static const ButtonNameSet s_nintendoNames = []()
{
    ButtonNameSet set = {};
    set[SDL_GAMEPAD_BUTTON_SOUTH] = { L"B", L"B Button" };
    set[SDL_GAMEPAD_BUTTON_EAST] = { L"A", L"A Button" };
    set[SDL_GAMEPAD_BUTTON_WEST] = { L"Y", L"Y Button" };
    set[SDL_GAMEPAD_BUTTON_NORTH] = { L"X", L"X Button" };
    set[SDL_GAMEPAD_BUTTON_LEFT_SHOULDER] = { L"L", L"L Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER] = { L"R", L"R Button" };
    set[SDL_GAMEPAD_BUTTON_LEFT_STICK] = { L"LS", L"Left Stick" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_STICK] = { L"RS", L"Right Stick" };
    set[SDL_GAMEPAD_BUTTON_BACK] = { L"-", L"- Button" };
    set[SDL_GAMEPAD_BUTTON_START] = { L"+", L"+ Button" };
    set[SDL_GAMEPAD_BUTTON_DPAD_UP] = { L"D-Up", L"D-Pad Up" };
    set[SDL_GAMEPAD_BUTTON_DPAD_DOWN] = { L"D-Down", L"D-Pad Down" };
    set[SDL_GAMEPAD_BUTTON_DPAD_LEFT] = { L"D-Left", L"D-Pad Left" };
    set[SDL_GAMEPAD_BUTTON_DPAD_RIGHT] = { L"D-Right", L"D-Pad Right" };
    set[SDL_GAMEPAD_BUTTON_MISC1] = { L"Capture", L"Capture Button" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE1] = { L"P1", L"Paddle 1" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE1] = { L"P3", L"Paddle 3" };
    set[SDL_GAMEPAD_BUTTON_RIGHT_PADDLE2] = { L"P2", L"Paddle 2" };
    set[SDL_GAMEPAD_BUTTON_LEFT_PADDLE2] = { L"P4", L"Paddle 4" };
    set[INPUT_LEFT_TRIGGER] = { L"ZL", L"ZL Trigger" };
    set[INPUT_RIGHT_TRIGGER] = { L"ZR", L"ZR Trigger" };
    return set;
}();

static const ButtonNameSet& GetButtonNameSet()
{
    switch (s_capabilities.style)
    {
        case GamepadStyle::PlayStation: return s_playstationNames;
        case GamepadStyle::Nintendo:    return s_nintendoNames;
        default:                        return s_xboxNames;
    }
}

// ==========================================================
// Key Simulation Mappings
// ==========================================================

struct KeySimulation
{
    int commandId;
    int virtualKey;
};

static constexpr KeySimulation s_keySimulations[] =
{
    { 13, VK_ESCAPE },  // Menu
    { 74, VK_F5 },      // Quicksave
    { 75, VK_F9 },      // Quickload
};

static int GetSimulatedKey(int commandId)
{
    for (const auto& sim : s_keySimulations)
    {
        if (sim.commandId == commandId)
            return sim.virtualKey;
    }

    return 0;
}

// ==========================================================
// Gyro Calibration Persistence
// ==========================================================

static std::string GetGyroCalibrationFolder()
{
    if (g_State.IsExpansion())
        return "..\\GyroCalibration\\";

    return "GyroCalibration\\";
}

static std::string GetGyroCalibrationFilePath(const char* serial)
{
    if (!serial || serial[0] == '\0')
        return "";

    std::string sanitized;
    for (const char* p = serial; *p; p++)
    {
        char c = *p;
        if (isalnum(static_cast<unsigned char>(c)) || c == '-' || c == '_')
            sanitized += c;
    }

    if (sanitized.empty())
        return "";

    return GetGyroCalibrationFolder() + sanitized + ".gyro";
}

static void SaveGyroCalibration()
{
    if (s_currentControllerSerial.empty())
        return;

    std::string folderPath = GetGyroCalibrationFolder();
    CreateDirectoryA(folderPath.c_str(), nullptr);

    std::string filePath = GetGyroCalibrationFilePath(s_currentControllerSerial.c_str());
    if (filePath.empty())
        return;

    std::ofstream file(filePath, std::ios::binary);
    if (!file)
        return;

    file.write(reinterpret_cast<const char*>(&s_gyroOffset.offsetX), sizeof(float));
    file.write(reinterpret_cast<const char*>(&s_gyroOffset.offsetY), sizeof(float));
    file.write(reinterpret_cast<const char*>(&s_gyroOffset.offsetZ), sizeof(float));

    s_gyroCalibrationSavedThisSession = true;
}

static bool LoadGyroCalibration(const char* serial)
{
    if (!serial || serial[0] == '\0')
        return false;

    std::string filePath = GetGyroCalibrationFilePath(serial);
    if (filePath.empty())
        return false;

    std::ifstream file(filePath, std::ios::binary);
    if (!file)
        return false;

    file.seekg(0, std::ios::end);
    if (file.tellg() != 0xC)
        return false;

    file.seekg(0, std::ios::beg);

    float offsetX = 0.0, offsetY = 0.0, offsetZ = 0.0;
    file.read(reinterpret_cast<char*>(&offsetX), sizeof(float));
    file.read(reinterpret_cast<char*>(&offsetY), sizeof(float));
    file.read(reinterpret_cast<char*>(&offsetZ), sizeof(float));

    if (!file)
        return false;

    s_gyroOffset.offsetX = offsetX;
    s_gyroOffset.offsetY = offsetY;
    s_gyroOffset.offsetZ = offsetZ;
    s_gyroOffset.hasInitialCalibration = true;

    return true;
}

// ==========================================================
// Frame Timing
// ==========================================================

static void UpdateFrameTiming()
{
    LARGE_INTEGER currentTime;
    QueryPerformanceCounter(&currentTime);

    s_frameTiming.deltaTime = static_cast<float>(currentTime.QuadPart - s_frameTiming.lastFrameTime.QuadPart) / static_cast<float>(s_frameTiming.frequency.QuadPart);
    s_frameTiming.deltaTime = std::clamp(s_frameTiming.deltaTime, 0.0001f, 0.1f);
    s_frameTiming.lastFrameTime = currentTime;
}

// ==========================================================
// Controller Database
// ==========================================================

static bool LoadGamepadMappings()
{
    const char* paths[] =
    {
        "gamecontrollerdb.txt",
        "../gamecontrollerdb.txt",
    };

    for (const char* path : paths)
    {
        int result = SDL_AddGamepadMappingsFromFile(path);
        if (result >= 0)
        {
            return true;
        }
    }

    return false;
}

// ==========================================================
// Capability Detection
// ==========================================================

static GamepadStyle DetectGamepadStyle(SDL_Gamepad* pGamepad)
{
    if (!pGamepad)
        return GamepadStyle::Unknown;

    SDL_GamepadType type = SDL_GetGamepadType(pGamepad);

    switch (type)
    {
        case SDL_GAMEPAD_TYPE_PS3:
        case SDL_GAMEPAD_TYPE_PS4:
        case SDL_GAMEPAD_TYPE_PS5:
            return GamepadStyle::PlayStation;

        default:
            break;
    }

    if (SDL_GetGamepadButtonLabel(pGamepad, SDL_GAMEPAD_BUTTON_SOUTH) == SDL_GAMEPAD_BUTTON_LABEL_B)
        return GamepadStyle::Nintendo;

    return GamepadStyle::Xbox;
}

static GamepadGlyphs DetectGamepadGlyphs(SDL_Gamepad* pGamepad)
{
    if (!pGamepad)
        return GamepadGlyphs::Xbox360;

    // Valve
    if (SDL_GetGamepadVendor(pGamepad) == 0x28DE)
    {
        switch (SDL_GetGamepadProduct(pGamepad))
        {
            case 0x1205: return GamepadGlyphs::SteamDeck;
            case 0x1102:
            case 0x1142: return GamepadGlyphs::SteamController;
        }
    }

    switch (SDL_GetGamepadType(pGamepad))
    {
        case SDL_GAMEPAD_TYPE_XBOXONE:
            // Share button
            return SDL_GamepadHasButton(pGamepad, SDL_GAMEPAD_BUTTON_MISC1) ? GamepadGlyphs::XboxSeries : GamepadGlyphs::XboxOne;

        case SDL_GAMEPAD_TYPE_PS3:                          return GamepadGlyphs::PS3;
        case SDL_GAMEPAD_TYPE_PS4:                          return GamepadGlyphs::PS4;
        case SDL_GAMEPAD_TYPE_PS5:                          return GamepadGlyphs::PS5;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO:          return GamepadGlyphs::SwitchPro;
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT:
        case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:  return GamepadGlyphs::JoyCon;
        case SDL_GAMEPAD_TYPE_GAMECUBE:                     return GamepadGlyphs::GameCube;
        case SDL_GAMEPAD_TYPE_STEAM:                        return GamepadGlyphs::SteamController;
        default:                                            return GamepadGlyphs::Xbox360;
    }
}

static void LoadGamepadCapabilities(SDL_Gamepad* pGamepad)
{
    s_capabilities = GamepadCapabilities();

    if (!pGamepad)
        return;

    s_capabilities.style = DetectGamepadStyle(pGamepad);
    s_capabilities.glyphs = DetectGamepadGlyphs(pGamepad);
    s_capabilities.hasTouchpad = SDL_GetNumGamepadTouchpads(pGamepad) > 0;
    s_capabilities.hasGyro = SDL_GamepadHasSensor(pGamepad, SDL_SENSOR_GYRO);
    s_capabilities.hasAccel = SDL_GamepadHasSensor(pGamepad, SDL_SENSOR_ACCEL);

    if (s_capabilities.hasGyro)
    {
        SDL_SetGamepadSensorEnabled(pGamepad, SDL_SENSOR_GYRO, true);

        const char* serial = SDL_GetGamepadSerial(pGamepad);
        if (serial && serial[0] != '\0')
        {
            s_currentControllerSerial = serial;

            if (s_gyroCalibrationPersistenceEnabled)
            {
                LoadGyroCalibration(serial);
            }
        }
        else
        {
            s_currentControllerSerial.clear();
        }

        s_gyroCalibrationSavedThisSession = false;
    }

    if (s_capabilities.hasAccel)
    {
        SDL_SetGamepadSensorEnabled(pGamepad, SDL_SENSOR_ACCEL, true);
    }
}

static void ResetControllerState()
{
    s_capabilities = GamepadCapabilities();
    s_gyroState = GyroState();
    s_gyroProcessing = GyroProcessingState();
    s_gyroOffset = GyroAutoOffset();
    s_gyroSamples = GyroSamples();
    s_gyroCalibrationSavedThisSession = false;
    s_currentControllerSerial.clear();

    s_inputMode = InputMode::None;
}

// ==========================================================
// Initialization / Shutdown
// ==========================================================

bool InitializeSDLGamepad()
{
    if (!SDL_InitSubSystem(SDL_INIT_GAMEPAD))
    {
        SDL_Quit();
        return false;
    }

    LoadGamepadMappings();

    const SDL_EventType unusedEvents[] =
    {
        SDL_EVENT_JOYSTICK_AXIS_MOTION, SDL_EVENT_JOYSTICK_BALL_MOTION, SDL_EVENT_JOYSTICK_HAT_MOTION,
        SDL_EVENT_JOYSTICK_BUTTON_DOWN, SDL_EVENT_JOYSTICK_BUTTON_UP,
        SDL_EVENT_GAMEPAD_AXIS_MOTION, SDL_EVENT_GAMEPAD_BUTTON_DOWN, SDL_EVENT_GAMEPAD_BUTTON_UP,
        SDL_EVENT_GAMEPAD_TOUCHPAD_DOWN, SDL_EVENT_GAMEPAD_TOUCHPAD_MOTION, SDL_EVENT_GAMEPAD_TOUCHPAD_UP,
    };
    for (SDL_EventType eventType : unusedEvents)
    {
        SDL_SetEventEnabled(eventType, false);
    }

    SDL_SetEventEnabled(SDL_EVENT_GAMEPAD_SENSOR_UPDATE, s_gyroConfig.isEnabled);

    QueryPerformanceFrequency(&s_frameTiming.frequency);
    QueryPerformanceCounter(&s_frameTiming.lastFrameTime);

    return true;
}

void ShutdownSDLGamepad()
{
    if (s_pGamepad)
    {
        SDL_CloseGamepad(s_pGamepad);
        s_pGamepad = nullptr;
    }

    ResetControllerState();
    s_frameTiming = FrameTiming();

    SDL_Quit();
}

// ==========================================================
// Accessors - Controller
// ==========================================================

SDL_Gamepad* GetGamepad()
{
    return s_pGamepad;
}

const GamepadCapabilities& GetCapabilities()
{
    return s_capabilities;
}

GamepadStyle GetGamepadStyle()
{
    return s_capabilities.style;
}

bool IsControllerConnected()
{
    return s_pGamepad && SDL_GamepadConnected(s_pGamepad);
}

// ==========================================================
// Accessors - Gyro
// ==========================================================

bool HasGyro()
{
    return s_capabilities.hasGyro;
}

bool IsGyroEnabled()
{
    return s_gyroConfig.isEnabled && s_capabilities.hasGyro;
}

const GyroState& GetGyroState()
{
    return s_gyroState;
}

// ==========================================================
// Configuration - Gyro
// ==========================================================

void SetGyroEnabled(bool enabled)
{
    s_gyroConfig.isEnabled = enabled;

    if (SDL_WasInit(SDL_INIT_GAMEPAD))
    {
        SDL_SetEventEnabled(SDL_EVENT_GAMEPAD_SENSOR_UPDATE, enabled);
    }
}

void SetGyroSensitivity(float sensitivity)
{
    s_gyroConfig.sensitivity = std::max(sensitivity, 0.0f);
}

void SetGyroSmoothing(float smoothing)
{
    s_gyroConfig.smoothing = std::clamp(smoothing, 0.001f, 0.1f);
}

void SetGyroInvertY(bool invert)
{
    s_gyroConfig.invertY = invert;
}

void SetGyroCalibrationPersistence(bool enabled)
{
    s_gyroCalibrationPersistenceEnabled = enabled;
}

void ResetGyroState()
{
    s_gyroProcessing.smoothedYaw = 0.0f;
    s_gyroProcessing.smoothedPitch = 0.0f;
    s_gyroProcessing.isInitialized = false;
    s_gyroOffset = GyroAutoOffset();
}

// ==========================================================
// Configuration - Rumble
// ==========================================================

void SetRumbleEnabled(bool enabled)
{
    s_rumbleEnabled = enabled;

    // If disabling, kill any currently active vibration immediately
    if (!s_rumbleEnabled && s_pGamepad)
    {
        SDL_RumbleGamepad(s_pGamepad, 0, 0, 0);
    }
}

// ==========================================================
// Gyro Auto-Calibration
// ==========================================================

static void ResetStillnessTracking()
{
    s_gyroOffset.stillnessTimer = 0.0f;
    s_gyroOffset.hasStartGrav = false;
    s_gyroOffset.maxGravAngleDuringWindow = 0.0f;
}

static void UpdateGyroOffset(float gyroX, float gyroY, float gyroZ, float accelX, float accelY, float accelZ, float deltaTime)
{
    if (!std::isfinite(deltaTime) || deltaTime <= 0.0f)
        return;

    float dt = fminf(deltaTime, 0.1f);

    if (!std::isfinite(gyroX) || !std::isfinite(gyroY) || !std::isfinite(gyroZ))
        return;
    if (!std::isfinite(accelX) || !std::isfinite(accelY) || !std::isfinite(accelZ))
        return;

    // Freeze guard: ignore exact duplicates since real sensors always have noise
    if (s_gyroOffset.sampleCount > 0)
    {
        int prevIdx = (s_gyroOffset.bufferIndex - 1 + GyroAutoOffset::BUFFER_SIZE) % GyroAutoOffset::BUFFER_SIZE;
        if (gyroX == s_gyroOffset.bufferX[prevIdx] && gyroY == s_gyroOffset.bufferY[prevIdx] && gyroZ == s_gyroOffset.bufferZ[prevIdx])
        {
            s_gyroOffset.pendingDt = fminf(s_gyroOffset.pendingDt + dt, 0.1f);
            return;
        }
    }

    // The second fminf is intentional. First cap limits incoming deltaTime, second cap
    // limits the sum after adding pendingDt. This ensures dt never exceeds 0.1s even when
    // accumulated time from skipped duplicate frames is added.
    dt = fminf(dt + s_gyroOffset.pendingDt, 0.1f);
    s_gyroOffset.pendingDt = 0.0f;

    // ==========================================================
    // Update Ring Buffer
    // ==========================================================

    int idx = s_gyroOffset.bufferIndex;

    if (s_gyroOffset.sampleCount >= GyroAutoOffset::BUFFER_SIZE)
    {
        s_gyroOffset.sumDt -= s_gyroOffset.bufferDt[idx];
    }

    s_gyroOffset.bufferX[idx] = gyroX;
    s_gyroOffset.bufferY[idx] = gyroY;
    s_gyroOffset.bufferZ[idx] = gyroZ;
    s_gyroOffset.bufferDt[idx] = dt;

    s_gyroOffset.sumDt += dt;

    s_gyroOffset.bufferIndex = (idx + 1) % GyroAutoOffset::BUFFER_SIZE;

    if (s_gyroOffset.sampleCount < GyroAutoOffset::BUFFER_SIZE)
        s_gyroOffset.sampleCount++;

    s_gyroOffset.resyncAccumulator += dt;
    if (s_gyroOffset.resyncAccumulator >= 2.0f)
    {
        s_gyroOffset.resyncAccumulator = 0.0f;
        s_gyroOffset.sumDt = 0.0;
        for (int i = 0; i < s_gyroOffset.sampleCount; i++)
        {
            int bufIdx = (s_gyroOffset.bufferIndex - s_gyroOffset.sampleCount + i + GyroAutoOffset::BUFFER_SIZE) % GyroAutoOffset::BUFFER_SIZE;
            s_gyroOffset.sumDt += s_gyroOffset.bufferDt[bufIdx];
        }
    }

    bool isFull = (s_gyroOffset.sampleCount >= GyroAutoOffset::BUFFER_SIZE);
    if ((s_gyroOffset.sumDt < 0.5f && !isFull) || s_gyroOffset.sampleCount < 2)
        return;

    // ==========================================================
    // Smooth Accelerometer
    // ==========================================================

    const float accelTau = 0.1f;
    float accelAlpha = 1.0f - expf(-dt / accelTau);

    if (!s_gyroOffset.hasSmoothedAccel)
    {
        s_gyroOffset.smAccelX = accelX;
        s_gyroOffset.smAccelY = accelY;
        s_gyroOffset.smAccelZ = accelZ;
        s_gyroOffset.hasSmoothedAccel = true;
    }
    else
    {
        s_gyroOffset.smAccelX += (accelX - s_gyroOffset.smAccelX) * accelAlpha;
        s_gyroOffset.smAccelY += (accelY - s_gyroOffset.smAccelY) * accelAlpha;
        s_gyroOffset.smAccelZ += (accelZ - s_gyroOffset.smAccelZ) * accelAlpha;
    }

    // ==========================================================
    // Thresholds
    // ==========================================================

    // Thresholds in radians (gravity angles) and rad/s (gyro rates)
    const float THRESH_GRAV_INIT = 0.0026f;       // 0.15 deg
    const float THRESH_GRAV_REFINE = 0.00087f;    // 0.05 deg
    const float THRESH_GRAV_SURFACE = 0.0035f;    // 0.20 deg
    const float THRESH_TREND = 0.0007f;           // 0.04 deg/s
    const float THRESH_INIT_SIGNAL = 0.35f;       // 20 deg/s
    const float THRESH_REFINE_HANDHELD = 0.0026f; // 0.15 deg/s
    const float THRESH_REFINE_SURFACE = 0.035f;   // 2.0 deg/s
    const float THRESH_RANGE = 0.17f;             // 10 deg/s peak to peak

    // ==========================================================
    // Gate 1: Gravity Magnitude
    // ==========================================================

    float accLenSq = s_gyroOffset.smAccelX * s_gyroOffset.smAccelX + s_gyroOffset.smAccelY * s_gyroOffset.smAccelY + s_gyroOffset.smAccelZ * s_gyroOffset.smAccelZ;

    if (accLenSq < 64.0f || accLenSq > 132.0f)
    {
        ResetStillnessTracking();
        return;
    }

    // ==========================================================
    // Cooldown
    // ==========================================================

    if (s_gyroOffset.stabilityCooldownTimer > 0.0f)
    {
        s_gyroOffset.stabilityCooldownTimer -= dt;
        s_gyroOffset.stillnessTimer = 0.0f;
        s_gyroOffset.hasStartGrav = false;
        return;
    }

    // ==========================================================
    // Anchor Initialization
    // ==========================================================

    float accLen = sqrtf(accLenSq);
    float normGravX = s_gyroOffset.smAccelX / accLen;
    float normGravY = s_gyroOffset.smAccelY / accLen;
    float normGravZ = s_gyroOffset.smAccelZ / accLen;

    if (!s_gyroOffset.hasStartGrav)
    {
        s_gyroOffset.startGravX = normGravX;
        s_gyroOffset.startGravY = normGravY;
        s_gyroOffset.startGravZ = normGravZ;
        s_gyroOffset.hasStartGrav = true;
        s_gyroOffset.maxGravAngleDuringWindow = 0.0f;
    }

    // ==========================================================
    // Gate 2: Gravity Stability
    // ==========================================================

    float dot = s_gyroOffset.startGravX * normGravX + s_gyroOffset.startGravY * normGravY + s_gyroOffset.startGravZ * normGravZ;

    float gravAngle = acosf(fmaxf(-1.0f, fminf(1.0f, dot)));

    if (gravAngle > s_gyroOffset.maxGravAngleDuringWindow)
        s_gyroOffset.maxGravAngleDuringWindow = gravAngle;

    float gravLimit = s_gyroOffset.hasInitialCalibration ? (s_gyroOffset.isSurfaceMode ? THRESH_GRAV_SURFACE : THRESH_GRAV_REFINE) : THRESH_GRAV_INIT;

    if (s_gyroOffset.maxGravAngleDuringWindow > gravLimit)
    {
        // Large movement (about 3 degrees) means the controller was picked up or put down.
        // This is the primary mechanism for exiting surface mode. The hysteresis exit in
        // Gate 3 is technically unreachable because you must pass this gate first, but the
        // large movement check here handles all real world pickup scenarios.
        if (s_gyroOffset.maxGravAngleDuringWindow > 0.05f)
            s_gyroOffset.isSurfaceMode = false;

        ResetStillnessTracking();
        s_gyroOffset.stabilityCooldownTimer = 1.0f;
        return;
    }

    // ==========================================================
    // Calculate Statistics (Time-Weighted)
    // ==========================================================

    // Time weighted statistics. We split the buffer into two halves by time to detect slow
    // drift (trend). Assigning boundary samples entirely to one bucket rather than splitting
    // them proportionally introduces at most 0.8% error at typical poll rates, which is
    // negligible for trend detection purposes.
    double sum1WX = 0, sum1WY = 0, sum1WZ = 0, time1 = 0;
    double sum2WX = 0, sum2WY = 0, sum2WZ = 0, time2 = 0;
    double halfTime = s_gyroOffset.sumDt * 0.5;
    double accumulatedTime = 0;

    int newestIdx = (s_gyroOffset.bufferIndex - 1 + GyroAutoOffset::BUFFER_SIZE) % GyroAutoOffset::BUFFER_SIZE;
    float minX = s_gyroOffset.bufferX[newestIdx], maxX = minX;
    float minY = s_gyroOffset.bufferY[newestIdx], maxY = minY;
    float minZ = s_gyroOffset.bufferZ[newestIdx], maxZ = minZ;

    for (int i = 0; i < s_gyroOffset.sampleCount; i++)
    {
        int bufIdx = (s_gyroOffset.bufferIndex - s_gyroOffset.sampleCount + i + GyroAutoOffset::BUFFER_SIZE) % GyroAutoOffset::BUFFER_SIZE;
        float gx = s_gyroOffset.bufferX[bufIdx];
        float gy = s_gyroOffset.bufferY[bufIdx];
        float gz = s_gyroOffset.bufferZ[bufIdx];
        float sampleDt = s_gyroOffset.bufferDt[bufIdx];

        if (gx < minX) minX = gx;
        if (gx > maxX) maxX = gx;
        if (gy < minY) minY = gy;
        if (gy > maxY) maxY = gy;
        if (gz < minZ) minZ = gz;
        if (gz > maxZ) maxZ = gz;

        if (accumulatedTime < halfTime)
        {
            sum1WX += gx * sampleDt;
            sum1WY += gy * sampleDt;
            sum1WZ += gz * sampleDt;
            time1 += sampleDt;
        }
        else
        {
            sum2WX += gx * sampleDt;
            sum2WY += gy * sampleDt;
            sum2WZ += gz * sampleDt;
            time2 += sampleDt;
        }
        accumulatedTime += sampleDt;
    }

    double totalTime = time1 + time2;
    float meanX = (float)((sum1WX + sum2WX) / totalTime);
    float meanY = (float)((sum1WY + sum2WY) / totalTime);
    float meanZ = (float)((sum1WZ + sum2WZ) / totalTime);
    float meanMag = sqrtf(meanX * meanX + meanY * meanY + meanZ * meanZ);

    // ==========================================================
    // Gate 3: Signal Guard
    // ==========================================================

    float maxRange = fmaxf(maxX - minX, fmaxf(maxY - minY, maxZ - minZ));

    if (maxRange > THRESH_RANGE)
    {
        ResetStillnessTracking();
        return;
    }

    if (!s_gyroOffset.hasInitialCalibration)
    {
        if (meanMag > THRESH_INIT_SIGNAL)
        {
            ResetStillnessTracking();
            return;
        }

        // Yaw spin detection prevents calibrating while the controller is being rotated flat
        // on a table (where gravity doesn't change). The 0.087 rad/s threshold (5 deg/s)
        // allows factory bias up to about 3 deg/s while catching real table spins. The check
        // only runs above this threshold so small meanMag values don't cause ratio instability.
        if (meanMag > 0.087f)
        {
            float yaw = fabsf(meanX * normGravX + meanY * normGravY + meanZ * normGravZ);
            if (yaw > meanMag * 0.9f)
            {
                ResetStillnessTracking();
                return;
            }
        }
    }
    else
    {
        float dx = meanX - s_gyroOffset.offsetX;
        float dy = meanY - s_gyroOffset.offsetY;
        float dz = meanZ - s_gyroOffset.offsetZ;
        float deviation = sqrtf(dx * dx + dy * dy + dz * dz);

        // Surface mode uses hysteresis to prevent thrashing. Enter threshold is tighter than
        // exit threshold. The 1 second stability requirement prevents false positives from
        // brief moments of steady hands during gameplay.
        const float SURFACE_ENTER_THRESH = 0.0017f;

        if (!s_gyroOffset.isSurfaceMode)
        {
            if (s_gyroOffset.maxGravAngleDuringWindow < SURFACE_ENTER_THRESH && s_gyroOffset.stillnessTimer > 1.0f)
                s_gyroOffset.isSurfaceMode = true;
        }

        float deviationLimit = s_gyroOffset.isSurfaceMode ? THRESH_REFINE_SURFACE : THRESH_REFINE_HANDHELD;

        if (deviation > deviationLimit)
        {
            ResetStillnessTracking();
            s_gyroOffset.stabilityCooldownTimer = 0.5f;
            return;
        }

        if (s_gyroOffset.isSurfaceMode && meanMag > 0.087f)
        {
            float yaw = fabsf(meanX * normGravX + meanY * normGravY + meanZ * normGravZ);
            if (yaw > meanMag * 0.9f)
            {
                ResetStillnessTracking();
                return;
            }
        }
    }

    // ==========================================================
    // Gate 4: Trend Stability
    // ==========================================================

    if (time1 <= 0.0 || time2 <= 0.0)
        return;

    float m1x = (float)(sum1WX / time1);
    float m1y = (float)(sum1WY / time1);
    float m1z = (float)(sum1WZ / time1);

    float m2x = (float)(sum2WX / time2);
    float m2y = (float)(sum2WY / time2);
    float m2z = (float)(sum2WZ / time2);

    float trend = fmaxf(fabsf(m2x - m1x), fmaxf(fabsf(m2y - m1y), fabsf(m2z - m1z)));

    if (trend > THRESH_TREND)
    {
        ResetStillnessTracking();
        s_gyroOffset.stabilityCooldownTimer = 0.5f;
        return;
    }

    // ==========================================================
    // Calibration
    // ==========================================================

    s_gyroOffset.stillnessTimer += dt;
    float requiredTime = s_gyroOffset.hasInitialCalibration ? 2.5f : 2.0f;

    if (s_gyroOffset.stillnessTimer > requiredTime)
    {
        if (!s_gyroOffset.hasInitialCalibration)
        {
            s_gyroOffset.offsetX = meanX;
            s_gyroOffset.offsetY = meanY;
            s_gyroOffset.offsetZ = meanZ;
            s_gyroOffset.hasInitialCalibration = true;

            // Anchor reset only happens after initial calibration. During refinement the
            // anchor persists to prevent drift creep from slow continuous rotation.
            s_gyroOffset.hasStartGrav = false;
            s_gyroOffset.maxGravAngleDuringWindow = 0.0f;
        }
        else
        {
            float updateInterval = requiredTime * 0.5f;
            const float DRIFT_CORRECTION_SPEED = 0.0026f;
            float maxStep = DRIFT_CORRECTION_SPEED * updateInterval;

            float diffX = meanX - s_gyroOffset.offsetX;
            float diffY = meanY - s_gyroOffset.offsetY;
            float diffZ = meanZ - s_gyroOffset.offsetZ;

            s_gyroOffset.offsetX += fmaxf(-maxStep, fminf(maxStep, diffX));
            s_gyroOffset.offsetY += fmaxf(-maxStep, fminf(maxStep, diffY));
            s_gyroOffset.offsetZ += fmaxf(-maxStep, fminf(maxStep, diffZ));
        }

        if (s_gyroCalibrationPersistenceEnabled && !s_gyroCalibrationSavedThisSession && !s_currentControllerSerial.empty())
        {
            SaveGyroCalibration();
        }

        s_gyroOffset.stillnessTimer = requiredTime * 0.5f;
    }
}

// ==========================================================
// Processing - Gyro
// ==========================================================

static void ProcessGyro()
{
    s_gyroState.isValid = false;

    if (!s_pGamepad || !s_gyroConfig.isEnabled || !s_capabilities.hasGyro)
    {
        s_gyroSamples = GyroSamples();
        return;
    }

    // Average every sample received since the last frame, the previous average is kept if none arrived
    if (s_gyroSamples.count > 0)
    {
        s_gyroSamples.averageX = s_gyroSamples.sumX / s_gyroSamples.count;
        s_gyroSamples.averageY = s_gyroSamples.sumY / s_gyroSamples.count;
        s_gyroSamples.averageZ = s_gyroSamples.sumZ / s_gyroSamples.count;
        s_gyroSamples.hasAverage = true;

        s_gyroSamples.sumX = 0.0f;
        s_gyroSamples.sumY = 0.0f;
        s_gyroSamples.sumZ = 0.0f;
        s_gyroSamples.count = 0;
    }

    float accel[3] = { 0.0f, 0.0f, 0.0f };

    if (s_gyroSamples.hasAverage && SDL_GetGamepadSensorData(s_pGamepad, SDL_SENSOR_ACCEL, accel, 3))
    {
        UpdateGyroOffset(s_gyroSamples.averageX, s_gyroSamples.averageY, s_gyroSamples.averageZ, accel[0], accel[1], accel[2], s_frameTiming.deltaTime);

        s_gyroState.x = s_gyroSamples.averageX - s_gyroOffset.offsetX;
        s_gyroState.y = s_gyroSamples.averageY - s_gyroOffset.offsetY;
        s_gyroState.z = s_gyroSamples.averageZ - s_gyroOffset.offsetZ;
        s_gyroState.isValid = true;
    }
}

void GetProcessedGyroDelta(float& outYaw, float& outPitch)
{
    outYaw = 0.0f;
    outPitch = 0.0f;

    if (!s_gyroConfig.isEnabled || !s_capabilities.hasGyro || !s_gyroState.isValid)
        return;

    // Initialize timing on first call
    if (!s_gyroProcessing.isInitialized)
    {
        QueryPerformanceFrequency(&s_gyroProcessing.frequency);
        QueryPerformanceCounter(&s_gyroProcessing.lastFrameTime);
        s_gyroProcessing.isInitialized = true;
    }

    // Calculate delta time
    LARGE_INTEGER currentTime;
    QueryPerformanceCounter(&currentTime);

    float deltaTime = static_cast<float>(currentTime.QuadPart - s_gyroProcessing.lastFrameTime.QuadPart) / static_cast<float>(s_gyroProcessing.frequency.QuadPart);
    s_gyroProcessing.lastFrameTime = currentTime;
    deltaTime = std::clamp(deltaTime, 0.0001f, 0.1f);

    float rawYaw = -s_gyroState.y;
    float rawPitch = -s_gyroState.x;

    if (s_gyroConfig.invertY) rawPitch = -rawPitch;

    // Soft tiered smoothing, slow movements are smoothed while fast movements stay responsive
    const float SMOOTH_THRESH_LOW = 0.087f;  // 5 deg/s
    const float SMOOTH_THRESH_HIGH = 0.175f; // 10 deg/s

    float magnitude = sqrtf(rawYaw * rawYaw + rawPitch * rawPitch);
    float directWeight = std::clamp((magnitude - SMOOTH_THRESH_LOW) / (SMOOTH_THRESH_HIGH - SMOOTH_THRESH_LOW), 0.0f, 1.0f);

    float smoothInputYaw = rawYaw * (1.0f - directWeight);
    float smoothInputPitch = rawPitch * (1.0f - directWeight);

    float smoothFactor = expf(-deltaTime / fmaxf(s_gyroConfig.smoothing, 0.001f));
    s_gyroProcessing.smoothedYaw = smoothInputYaw + (s_gyroProcessing.smoothedYaw - smoothInputYaw) * smoothFactor;
    s_gyroProcessing.smoothedPitch = smoothInputPitch + (s_gyroProcessing.smoothedPitch - smoothInputPitch) * smoothFactor;

    outYaw = (rawYaw * directWeight + s_gyroProcessing.smoothedYaw) * deltaTime * s_gyroConfig.sensitivity;
    outPitch = (rawPitch * directWeight + s_gyroProcessing.smoothedPitch) * deltaTime * s_gyroConfig.sensitivity;
}

// ==========================================================
// Internal Helpers
// ==========================================================

static void NotifyHUDConnectionChange()
{
    if (g_State.CHUDWeaponList && g_State.CHUDGrenadeList)
    {
        HUDWeaponListUpdateTriggerNames(g_State.CHUDWeaponList);
        HUDGrenadeListUpdateTriggerNames(g_State.CHUDGrenadeList);
        HUDSwapUpdateTriggerName();
    }

    RefreshButtonGlyphs();
}

static int GetStickDirectionValue(int direction)
{
    Sint16 lx = SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_LEFTX);
    Sint16 ly = SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_LEFTY);
    Sint16 rx = SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_RIGHTX);
    Sint16 ry = SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_RIGHTY);

    switch (direction)
    {
        case 0: return std::max(-ly, -ry); // Up
        case 1: return std::max(ly, ry);   // Down
        case 2: return std::max(-lx, -rx); // Left
        case 3: return std::max(lx, rx);   // Right
        default: return 0;
    }
}

static Uint32 ReadInputs()
{
    Uint32 inputs = 0;

    // Released at a lower value, an axis near the threshold would switch every frame
    auto addAxis = [&inputs](int input, int value, int threshold)
    {
        Uint32 bit = 1u << input;
        if (value > ((s_inputs & bit) ? threshold * 3 / 4 : threshold))
        {
            inputs |= bit;
        }
    };

    for (int i = 0; i < SDL_GAMEPAD_BUTTON_COUNT; i++)
    {
        if (SDL_GetGamepadButton(s_pGamepad, static_cast<SDL_GamepadButton>(i)))
        {
            inputs |= 1u << i;
        }
    }

    addAxis(INPUT_LEFT_TRIGGER, SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_LEFT_TRIGGER), TRIGGER_THRESHOLD);
    addAxis(INPUT_RIGHT_TRIGGER, SDL_GetGamepadAxis(s_pGamepad, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER), TRIGGER_THRESHOLD);

    for (int i = 0; i < 4; i++)
    {
        addAxis(INPUT_STICK_UP + i, GetStickDirectionValue(i), STICK_DEADZONE);
    }

    return inputs;
}

static bool IsInputPressed(int input)
{
    return (s_inputs & ~s_ignoredInputs) & (1u << input);
}

static InputMode GetInputMode()
{
    if (!g_State.pIsMsgBoxVisible || !g_Controller.isConnected || g_State.isConsoleOpen || GetForegroundWindow() != g_State.hWnd)
        return InputMode::None;

    if (*g_State.pIsMsgBoxVisible)
        return InputMode::MessageBox;

    return g_State.isPlaying ? InputMode::Game : InputMode::Menu;
}

// Held inputs do nothing until released, the same rule as 'CBindMgr::ClearAllCommands'
static void SetInputMode(InputMode mode)
{
    s_inputMode = mode;
    s_ignoredInputs = s_inputs;

    for (Binding& binding : s_bindings)
    {
        binding.isPressed = false;
    }

    for (ButtonState& state : g_Controller.menuButtons)
    {
        state = {};
    }

    for (TouchpadState& touchpad : s_touchpads)
    {
        touchpad = {};
    }
}

bool IsGameplayInputActive()
{
    // Input lock of the bind manager
    return s_inputMode == InputMode::Game && (!g_State.pBindMgr || *(bool*)(g_State.pBindMgr + 0x4C));
}

static void UpdateCommands(const bool (&isOn)[MAX_COMMAND_ID + 1])
{
    bool isLocked = s_inputMode == InputMode::Game && !IsGameplayInputActive();

    for (int i = 0; i <= MAX_COMMAND_ID; i++)
    {
        if (isOn[i] == g_Controller.commandActive[i])
            continue;

        // like 'CBindMgr::Update'
        int simulatedKey = GetSimulatedKey(i);
        if (isLocked && simulatedKey == 0)
            continue;

        g_Controller.commandActive[i] = isOn[i];

        if (simulatedKey != 0)
        {
            if (isOn[i])
            {
                PostMessage(g_State.hWnd, WM_KEYDOWN, simulatedKey, SIMULATED_KEY_FLAG);
                PostMessage(g_State.hWnd, WM_KEYUP, simulatedKey, SIMULATED_KEY_FLAG);
            }
        }
        else if (isOn[i])
        {
            OnCommandOn(g_State.pGameClientShell, i);
        }
        else
        {
            OnCommandOff(g_State.pGameClientShell, i);
        }
    }
}

// ==========================================================
// Input Mode Tracking
// ==========================================================

static void UpdateInputMode(bool usingController)
{
    if (usingController)
    {
        SetThreadExecutionState(ES_DISPLAY_REQUIRED | ES_SYSTEM_REQUIRED);
    }

    if (g_Controller.usingControllerInput != usingController)
    {
        g_Controller.usingControllerInput = usingController;
        g_Controller.touchpadCursorActive = false;
        NotifyHUDConnectionChange();

        if (g_State.pUseCursor)
        {
            if (!g_State.isAllowedToUseCursor && !usingController)
            {
                return;
            }

            UseCursor(g_State.pUseCursor, !usingController, g_State.shouldLockCursorToCenter);
        }
    }
}

void OnKeyboardMouseInput()
{
    if (g_Controller.usingControllerInput && g_Controller.isConnected)
    {
        UpdateInputMode(false);
    }
}

bool ShouldShowControllerPrompts()
{
    return g_Controller.isConnected && g_Controller.usingControllerInput;
}

// ==========================================================
// Processing - Touchpad
// ==========================================================

static void ShowTouchpadCursor(bool isVisible)
{
    if (g_Controller.touchpadCursorActive == isVisible || !g_State.pUseCursor)
        return;

    if (isVisible && (!ShouldShowControllerPrompts() || !g_State.isAllowedToUseCursor))
        return;

    g_Controller.touchpadCursorActive = isVisible;
    UseCursor(g_State.pUseCursor, isVisible, g_State.shouldLockCursorToCenter);
}

static void SendTouchpadInput(DWORD flags, LONG x = 0, LONG y = 0)
{
    INPUT input = {};
    input.type = INPUT_MOUSE;
    input.mi.dwFlags = flags;
    input.mi.dx = x;
    input.mi.dy = y;
    SendInput(1, &input, sizeof(INPUT));

    g_Controller.lastTouchpadInputTime = GetTickCount64();
}

static void ProcessTouchpadMouse()
{
    int numTouchpads = SDL_GetNumGamepadTouchpads(s_pGamepad);

    for (int tp = 0; tp < numTouchpads && tp < MAX_TOUCHPADS; tp++)
    {
        TouchpadState& touchpad = s_touchpads[tp];
        int numFingers = SDL_GetNumGamepadTouchpadFingers(s_pGamepad, tp);

        for (int finger = 0; finger < numFingers && finger < MAX_FINGERS; finger++)
        {
            bool fingerDown = false;
            float x = 0.0f, y = 0.0f, pressure = 0.0f;

            if (!SDL_GetGamepadTouchpadFinger(s_pGamepad, tp, finger, &fingerDown, &x, &y, &pressure))
                continue;

            if (!fingerDown)
            {
                if (touchpad.finger == finger)
                {
                    touchpad.finger = -1;
                }

                continue;
            }

            if (touchpad.finger < 0)
            {
                touchpad = { finger, x, y };
            }

            if (touchpad.finger != finger)
                continue;

            touchpad.moveX += (x - touchpad.lastX) * g_TouchpadConfig.currentWidth;
            touchpad.moveY += (y - touchpad.lastY) * g_TouchpadConfig.currentHeight;
            touchpad.lastX = x;
            touchpad.lastY = y;

            LONG moveX = static_cast<LONG>(touchpad.moveX);
            LONG moveY = static_cast<LONG>(touchpad.moveY);

            if (moveX != 0 || moveY != 0)
            {
                touchpad.moveX -= moveX;
                touchpad.moveY -= moveY;

                // Show cursor in menus while using touchpad
                ShowTouchpadCursor(true);
                SendTouchpadInput(MOUSEEVENTF_MOVE, moveX, moveY);
            }
        }
    }
}

static void UpdateTouchpadClick(bool isPressed)
{
    if (isPressed == s_isTouchpadPressed)
        return;

    s_isTouchpadPressed = isPressed;

    if (isPressed)
    {
        ShowTouchpadCursor(true);
    }

    SendTouchpadInput(isPressed ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP);
}

bool IsTouchpadRecentlyUsed()
{
    return (GetTickCount64() - g_Controller.lastTouchpadInputTime) <= 100;
}

// ==========================================================
// Button Names
// ==========================================================

static const Binding* FindBinding(int commandId, bool isHold)
{
    for (const Binding& binding : s_bindings)
    {
        if (isHold ? (binding.hold == commandId && binding.holdTime > 0) : binding.tap == commandId)
            return &binding;
    }

    return nullptr;
}

const wchar_t* GetGamepadButtonPrompt(int commandId, bool shortName)
{
    static wchar_t s_promptBuffers[4][64];
    static int s_promptIndex = 0;
    wchar_t* buffer = s_promptBuffers[s_promptIndex++ & 3];

    const Binding* tapBinding = FindBinding(commandId, false);
    const Binding* binding = tapBinding ? tapBinding : FindBinding(commandId, true);
    if (!binding)
        return nullptr;

    // The glyph takes the place of the name when there is one
    wchar_t glyph[2] = { GetGamepadButtonGlyph(binding->input), L'\0' };
    const wchar_t* buttonName = glyph[0] ? glyph : GetGamepadInputName(binding->input, shortName);

    swprintf_s(buffer, 64, tapBinding ? L"%s" : L"Hold %s", buttonName);
    return buffer;
}

const wchar_t* GetGamepadInputName(int input, bool shortName)
{
    const ButtonNames& names = GetButtonNameSet()[input];
    if (!names.shortName)
        return L"";

    return shortName ? names.shortName : names.longName;
}

wchar_t GetGamepadButtonGlyph(int input)
{
    return g_State.hasButtonGlyphs ? static_cast<wchar_t>(BUTTON_GLYPH_CHAR + input) : 0;
}

SDL_GamepadButton GetGamepadMenuButton(bool isConfirm)
{
    if (s_capabilities.style == GamepadStyle::Nintendo)
        return isConfirm ? SDL_GAMEPAD_BUTTON_EAST : SDL_GAMEPAD_BUTTON_SOUTH;

    return isConfirm ? SDL_GAMEPAD_BUTTON_SOUTH : SDL_GAMEPAD_BUTTON_EAST;
}

// Re-reads the trigger names cached by the HUD after the button mapping changed
void RefreshGamepadPrompts()
{
    if (!g_State.CHUDWeaponList || !g_State.CHUDGrenadeList || !HUDWeaponListUpdateTriggerNames || !HUDGrenadeListUpdateTriggerNames || !HUDSwapUpdateTriggerName)
        return;

    NotifyHUDConnectionChange();
}

// ==========================================================
// Event Processing
// ==========================================================

static void OnGamepadConnected(SDL_JoystickID deviceId)
{
    if (s_pGamepad)
        return;

    s_pGamepad = SDL_OpenGamepad(deviceId);
    if (s_pGamepad)
    {
        LoadGamepadCapabilities(s_pGamepad);
    }
}

static void OnGamepadDisconnected(SDL_JoystickID deviceId)
{
    if (!s_pGamepad)
        return;

    if (deviceId == SDL_GetGamepadID(s_pGamepad))
    {
        SDL_CloseGamepad(s_pGamepad);
        s_pGamepad = nullptr;
        ResetControllerState();

        // Try to connect to another available gamepad
        int count = 0;
        SDL_JoystickID* gamepads = SDL_GetGamepads(&count);
        if (gamepads)
        {
            for (int i = 0; i < count; i++)
            {
                s_pGamepad = SDL_OpenGamepad(gamepads[i]);
                if (s_pGamepad)
                {
                    LoadGamepadCapabilities(s_pGamepad);
                    break;
                }
            }

            SDL_free(gamepads);
        }
    }
}

static void OnGamepadSensorUpdate(const SDL_GamepadSensorEvent& sensorEvent)
{
    if (!s_pGamepad || sensorEvent.sensor != SDL_SENSOR_GYRO || sensorEvent.which != SDL_GetGamepadID(s_pGamepad))
        return;

    s_gyroSamples.sumX += sensorEvent.data[0];
    s_gyroSamples.sumY += sensorEvent.data[1];
    s_gyroSamples.sumZ += sensorEvent.data[2];
    s_gyroSamples.count++;
}

static void ProcessSDLEvents()
{
    // SDL removes a waiting 'WM_QUIT', the first call can post it while it handles a focus change
    MSG msg;
    if (PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE) || PeekMessageW(&msg, nullptr, WM_QUIT, WM_QUIT, PM_NOREMOVE))
        return;

    SDL_Event event;
    while (SDL_PollEvent(&event))
    {
        switch (event.type)
        {
            case SDL_EVENT_GAMEPAD_ADDED:
                OnGamepadConnected(event.gdevice.which);
                break;

            case SDL_EVENT_GAMEPAD_REMOVED:
                OnGamepadDisconnected(event.gdevice.which);
                break;

            case SDL_EVENT_GAMEPAD_SENSOR_UPDATE:
                OnGamepadSensorUpdate(event.gsensor);
                break;
        }
    }

    // SDL hang workaround
    if (g_State.hWnd && !IsWindow(g_State.hWnd))
    {
        PostQuitMessage(0);
    }
}

// ==========================================================
// Gameplay Input Handlers
// ==========================================================

static void OnButtonPressed()
{
    ShowTouchpadCursor(false);
    UpdateInputMode(true);
}

// Activate instead of Reload
static int GetContextCommand(int commandId)
{
    bool canActivate = g_State.canActivate || g_State.canSwap || g_State.isOperatingTurret;
    return (commandId == 88 && canActivate) ? 87 : commandId;
}

static void ProcessGameplayInput(bool (&isOn)[MAX_COMMAND_ID + 1])
{
    const ULONGLONG now = GetTickCount64();

    for (Binding& binding : s_bindings)
    {
        if (binding.tap <= 0 && binding.hold <= 0)
            continue;

        bool wasPressed = binding.isPressed;
        binding.isPressed = IsInputPressed(binding.input);

        if (binding.isPressed && !wasPressed)
        {
            OnButtonPressed();
            binding.pressTime = now;
            binding.command = GetContextCommand(binding.tap);
            binding.isTriggered = binding.hold <= 0 || binding.holdTime <= 0;
        }
        else if (binding.isPressed && !binding.isTriggered && now - binding.pressTime >= static_cast<ULONGLONG>(binding.holdTime))
        {
            binding.command = GetContextCommand(binding.hold);
            binding.isTriggered = true;
        }

        bool isTap = wasPressed && !binding.isPressed && !binding.isTriggered;

        if (binding.command > 0 && ((binding.isPressed && binding.isTriggered) || isTap))
        {
            isOn[binding.command] = true;
        }
    }
}

// ==========================================================
// Menu Navigation
// ==========================================================

static void ProcessMenuNavigation()
{
    const ULONGLONG currentTime = GetTickCount64();

    SDL_GamepadButton confirmButton = GetGamepadMenuButton(true);
    SDL_GamepadButton cancelButton = GetGamepadMenuButton(false);

    const struct { SDL_GamepadButton button; int vkey; } menuNavigation[] =
    {
        { SDL_GAMEPAD_BUTTON_DPAD_UP,    VK_UP },
        { SDL_GAMEPAD_BUTTON_DPAD_DOWN,  VK_DOWN },
        { SDL_GAMEPAD_BUTTON_DPAD_LEFT,  VK_LEFT },
        { SDL_GAMEPAD_BUTTON_DPAD_RIGHT, VK_RIGHT },
        { confirmButton,                 VK_RETURN },
        { cancelButton,                  VK_ESCAPE },
        { SDL_GAMEPAD_BUTTON_START,      VK_ESCAPE },
    };

    int directionValue[4];
    int activeDirection = -1;

    for (int i = 0; i < 4; i++)
    {
        int stickValue = IsInputPressed(INPUT_STICK_UP + i) ? GetStickDirectionValue(i) : 0;
        directionValue[i] = IsInputPressed(menuNavigation[i].button) ? SDL_JOYSTICK_AXIS_MAX : stickValue;

        if (g_Controller.menuButtons[i].isPressed && directionValue[i] > 0)
        {
            activeDirection = i;
        }
    }

    if (activeDirection < 0)
    {
        for (int i = 0; i < 4; i++)
        {
            bool isNewPush = directionValue[i] > 0 && !g_Controller.menuButtons[i].wasHandled;
            if (isNewPush && (activeDirection < 0 || directionValue[i] > directionValue[activeDirection]))
                activeDirection = i;
        }
    }

    for (int i = 0; i < 7; i++)
    {
        auto& btnState = g_Controller.menuButtons[i];
        bool pressed = false;

        if (i < 4) // D-Pad directions
        {
            pressed = (i == activeDirection);

            btnState.wasHandled = directionValue[i] > 0;

            // Repeat while held
            if (pressed && btnState.isPressed)
            {
                ULONGLONG elapsed = currentTime - btnState.pressStartTime;
                ULONGLONG sinceLast = currentTime - btnState.lastRepeatTime;

                if (elapsed > MENU_REPEAT_DELAY && sinceLast > MENU_REPEAT_RATE)
                {
                    PostMessage(g_State.hWnd, WM_KEYDOWN, menuNavigation[i].vkey, SIMULATED_KEY_FLAG);
                    btnState.lastRepeatTime = currentTime;
                }
            }
        }
        else // Confirm/Cancel buttons, Start only closes the pause menu
        {
            bool canUseButton = i < 6 || (g_State.isPauseMenuOpen && s_inputMode == InputMode::Menu);
            pressed = canUseButton && IsInputPressed(menuNavigation[i].button);
        }

        // State change (press/release)
        if (pressed != btnState.isPressed)
        {
            PostMessage(g_State.hWnd, pressed ? WM_KEYDOWN : WM_KEYUP, menuNavigation[i].vkey, SIMULATED_KEY_FLAG);
            btnState.isPressed = pressed;

            if (pressed)
            {
                OnButtonPressed();
                btnState.pressStartTime = currentTime;
                btnState.lastRepeatTime = currentTime;
            }
            else
            {
                btnState.pressStartTime = 0;
                btnState.lastRepeatTime = 0;
            }
        }
    }

    // Shoulder buttons for CPU/GPU settings navigation
    auto HandleShoulderSetting = [](SDL_GamepadButton button, ButtonState& state, int direction)
    {
        bool pressed = IsInputPressed(button);
        if (pressed != state.isPressed)
        {
            if (pressed && g_State.pCurrentType != 0 && g_State.maxCurrentType != -1)
            {
                g_State.currentType = (g_State.currentType + direction + g_State.maxCurrentType) % g_State.maxCurrentType;
                SetCurrentType(g_State.pCurrentType, g_State.currentType);
            }
            state.isPressed = pressed;
        }
    };

    HandleShoulderSetting(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, g_Controller.leftShoulderState, -1);
    HandleShoulderSetting(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, g_Controller.rightShoulderState, 1);
}

// ==========================================================
// Main Poll Function
// ==========================================================

void PollController()
{
    UpdateFrameTiming();
    ProcessSDLEvents();

    // Update connection state
    bool wasConnected = g_Controller.isConnected;
    g_Controller.isConnected = IsControllerConnected();

    if (wasConnected != g_Controller.isConnected)
    {
        if (!g_Controller.isConnected)
        {
            UpdateInputMode(false);
        }

        NotifyHUDConnectionChange();
    }

    s_inputs = g_Controller.isConnected ? ReadInputs() : 0;

    InputMode mode = GetInputMode();
    if (mode != s_inputMode)
    {
        SetInputMode(mode);
    }

    s_ignoredInputs &= s_inputs;

    if (g_Controller.isConnected && !g_State.isConsoleOpen)
    {
        ProcessGyro();
    }

    bool canUseTouchpad = mode != InputMode::None && TouchpadEnabled && s_capabilities.hasTouchpad;
    if (canUseTouchpad)
    {
        ProcessTouchpadMouse();
    }

    UpdateTouchpadClick(canUseTouchpad && IsInputPressed(SDL_GAMEPAD_BUTTON_TOUCHPAD));

    bool isOn[MAX_COMMAND_ID + 1] = {};

    if (mode == InputMode::Game)
    {
        ProcessGameplayInput(isOn);
    }
    else if (mode != InputMode::None)
    {
        ProcessMenuNavigation();
    }

    UpdateCommands(isOn);
}

// ==========================================================
// Utilities
// ==========================================================

void SetGamepadRumble(Uint16 lowFreq, Uint16 highFreq, Uint32 durationMs, int priority)
{
    if (!s_pGamepad || !s_rumbleEnabled)
        return;

    ULONGLONG now = GetTickCount64();
    auto& rumble = g_Controller.rumble;

    if (now < rumble.endTime && priority < rumble.activePriority)
        return;

    SDL_RumbleGamepad(s_pGamepad, lowFreq, highFreq, durationMs);

    rumble.activePriority = priority;
    rumble.endTime = now + durationMs;
}