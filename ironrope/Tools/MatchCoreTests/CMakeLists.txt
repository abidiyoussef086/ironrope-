# Builds the engine-free match logic and its tests without Unreal.
cmake_minimum_required(VERSION 3.20)
project(MatchCoreTests CXX)
enable_testing()

set(CORE ${CMAKE_CURRENT_SOURCE_DIR}/../../Source/MatchCore)

add_executable(MatchCoreTests
	Main.cpp
	${CORE}/Private/MatchRules.cpp
	${CORE}/Private/MatchReferee.cpp
	${CORE}/Private/WrestlingMatch.cpp
	${CORE}/Private/OpponentBrain.cpp
	${CORE}/Private/Tests/MatchScenarios.cpp
	${CORE}/Private/Tests/CombatScenarios.cpp)

target_compile_features(MatchCoreTests PRIVATE cxx_std_20)
target_include_directories(MatchCoreTests PRIVATE ${CORE}/Public ${CORE}/Private/Tests)

# Unreal Build Tool normally provides these two.
target_compile_definitions(MatchCoreTests PRIVATE MATCHCORE_API= WITH_DEV_AUTOMATION_TESTS=1)

# Unreal builds without exceptions or RTTI and treats most warnings as errors.
if(MSVC)
	target_compile_options(MatchCoreTests PRIVATE /W4 /WX /permissive-)
else()
	target_compile_options(MatchCoreTests PRIVATE -Wall -Wextra -Wshadow -Wundef -Werror -fno-exceptions -fno-rtti)
endif()

add_test(NAME MatchCore COMMAND MatchCoreTests)

# Renders the game's generated sounds to sounds.wav and checks their levels.
set(GAME ${CMAKE_CURRENT_SOURCE_DIR}/../../Source/Ironrope)
add_executable(SoundPreview ../SoundPreview/Main.cpp ${GAME}/Audio/ArenaSynth.cpp)
target_compile_features(SoundPreview PRIVATE cxx_std_20)
target_include_directories(SoundPreview PRIVATE ${GAME})
if(MSVC)
	target_compile_options(SoundPreview PRIVATE /W4 /WX /permissive- /D_CRT_SECURE_NO_WARNINGS)
else()
	target_compile_options(SoundPreview PRIVATE -Wall -Wextra -Wshadow -Werror -fno-exceptions -fno-rtti)
endif()
add_test(NAME SoundPreview COMMAND SoundPreview)
