#if defined(ARDUINO_PROFFIEBOARD_V1) && defined(STM32L433xx)
static_assert(PROFFIEBOARD_VERSION == 1, "Expected Proffieboard V1");
#elif defined(ARDUINO_PROFFIEBOARD_V2) && defined(STM32L433xx)
static_assert(PROFFIEBOARD_VERSION == 2, "Expected Proffieboard V2");
#elif defined(ARDUINO_PROFFIEBOARD_V3) && defined(STM32L452xx)
static_assert(PROFFIEBOARD_VERSION == 3, "Expected Proffieboard V3");
#else
#error "Unsupported board or MCU"
#endif

void setup() {}
void loop() {}
