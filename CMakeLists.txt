cmake_minimum_required(VERSION 3.21)
project(Orkinizer VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

option(ORKINIZER_BUILD_TESTS "Build Orkinizer test suites" ON)
option(ORKINIZER_SANITIZE "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)

find_package(Qt6 6.5 REQUIRED COMPONENTS Core Widgets Sql Svg Test)
if(UNIX AND NOT APPLE)
  find_package(Qt6 REQUIRED COMPONENTS DBus)
endif()

function(orkinizer_set_warnings target)
  target_compile_options(${target} PRIVATE
    $<$<CXX_COMPILER_ID:GNU,Clang>:-Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion>
  )
  if(ORKINIZER_SANITIZE)
    target_compile_options(${target} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
    target_link_options(${target} PRIVATE -fsanitize=address,undefined)
  endif()
endfunction()

add_library(orkinizer_core STATIC
  src/domain/models.h
  src/domain/models.cpp
  src/domain/inputs.h
  src/domain/result.h
  src/domain/validation.h
  src/domain/validation.cpp
  src/domain/reminder_schedule.h
  src/domain/reminder_schedule.cpp
  src/data/database.h
  src/data/database.cpp
  src/data/mappers.h
  src/data/mappers.cpp
  src/data/goal_repository.h
  src/data/goal_repository.cpp
  src/data/plan_repository.h
  src/data/plan_repository.cpp
  src/data/checklist_repository.h
  src/data/checklist_repository.cpp
  src/data/note_repository.h
  src/data/note_repository.cpp
  src/data/reminder_repository.h
  src/data/reminder_repository.cpp
  src/data/backup_repository.h
  src/data/backup_repository.cpp
  src/services/goal_service.h
  src/services/goal_service.cpp
  src/services/plan_service.h
  src/services/plan_service.cpp
  src/services/checklist_service.h
  src/services/checklist_service.cpp
  src/services/library_service.h
  src/services/library_service.cpp
  src/services/reminder_service.h
  src/services/reminder_service.cpp
  src/services/today_service.h
  src/services/today_service.cpp
  src/services/backup_service.h
  src/services/backup_service.cpp
  src/platform/clock.h
  src/platform/notification_port.h
  src/platform/linux_notifier.h
  src/platform/linux_notifier.cpp
  src/platform/reminder_scheduler.h
  src/platform/reminder_scheduler.cpp
)
target_include_directories(orkinizer_core PUBLIC src)
target_link_libraries(orkinizer_core PUBLIC Qt6::Core Qt6::Sql)
if(UNIX AND NOT APPLE)
  target_link_libraries(orkinizer_core PUBLIC Qt6::DBus)
  target_compile_definitions(orkinizer_core PUBLIC ORKINIZER_HAVE_DBUS=1)
endif()
orkinizer_set_warnings(orkinizer_core)

add_library(orkinizer_ui STATIC
  src/ui/theme.h
  src/ui/theme.cpp
  src/ui/icons.h
  src/ui/icons.cpp
  src/ui/format_utils.h
  src/ui/format_utils.cpp
  src/ui/widgets.h
  src/ui/widgets.cpp
  src/ui/dialogs.h
  src/ui/dialogs.cpp
  src/ui/checklist_card.h
  src/ui/checklist_card.cpp
  src/ui/today_page.h
  src/ui/today_page.cpp
  src/ui/goals_page.h
  src/ui/goals_page.cpp
  src/ui/plans_page.h
  src/ui/plans_page.cpp
  src/ui/library_page.h
  src/ui/library_page.cpp
  src/ui/reminders_page.h
  src/ui/reminders_page.cpp
  src/ui/settings_page.h
  src/ui/settings_page.cpp
  src/ui/analytics_page.h
  src/ui/analytics_page.cpp
  src/ui/assistant_page.h
  src/ui/assistant_page.cpp
  src/ui/main_window.h
  src/ui/main_window.cpp
)
target_include_directories(orkinizer_ui PUBLIC src)
target_link_libraries(orkinizer_ui PUBLIC orkinizer_core Qt6::Widgets Qt6::Svg)
orkinizer_set_warnings(orkinizer_ui)

add_executable(orkinizer
  src/app/main.cpp
  resources.qrc
)
target_link_libraries(orkinizer PRIVATE orkinizer_ui)
target_compile_definitions(orkinizer PRIVATE ORKINIZER_VERSION="${PROJECT_VERSION}")
orkinizer_set_warnings(orkinizer)

install(TARGETS orkinizer RUNTIME DESTINATION bin)
install(FILES assets/fonts/OFL.txt THIRD_PARTY_NOTICES.md DESTINATION share/doc/orkinizer)

if(ORKINIZER_BUILD_TESTS)
  enable_testing()
  add_executable(orkinizer_backend_tests
    tests/test_backend.cpp
    resources.qrc
  )
  target_link_libraries(orkinizer_backend_tests PRIVATE orkinizer_core Qt6::Test)
  orkinizer_set_warnings(orkinizer_backend_tests)
  add_test(NAME backend_tests COMMAND orkinizer_backend_tests)

  add_executable(orkinizer_ui_tests
    tests/test_ui.cpp
    resources.qrc
  )
  target_link_libraries(orkinizer_ui_tests PRIVATE orkinizer_ui Qt6::Test)
  orkinizer_set_warnings(orkinizer_ui_tests)
  add_test(NAME ui_tests COMMAND orkinizer_ui_tests)
  set_tests_properties(ui_tests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()
