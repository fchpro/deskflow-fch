# SPDX-FileCopyrightText: (C) 2025 Deskflow Developers
# SPDX-License-Identifier: MIT

if(WIN32)
  set(extra_libs version app mt net)
endif()

create_test(
  NAME ServerConfigTests
  DEPENDS server
  LIBS base arch ${extra_libs}
  SOURCE ServerConfigTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)

create_test(
  NAME ServerTests
  DEPENDS server
  LIBS base arch ${extra_libs}
  SOURCE ServerTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)


create_test(
  NAME MouseMoveCoalescerTests
  DEPENDS server
  LIBS base arch ${extra_libs}
  SOURCE MouseMoveCoalescerTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)

create_test(
  NAME ScreenEntryGuardTests
  DEPENDS server
  LIBS base arch ${extra_libs}
  SOURCE ScreenEntryGuardTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)

create_test(
  NAME LeftModifierSwapTests
  DEPENDS server
  LIBS base arch ${extra_libs}
  SOURCE LeftModifierSwapTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)

create_test(
  NAME ClientProxyClipboardTests
  DEPENDS server
  LIBS base arch app io ${extra_libs}
  SOURCE ClientProxyClipboardTests.cpp
  WORKING_DIRECTORY "${CMAKE_BINARY_DIR}/src/lib/server"
)
