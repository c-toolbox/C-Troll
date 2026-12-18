##########################################################################################
#                                                                                        #
# Copyright (c) 2016-2026                                                                #
# Alexander Bock                                                                         #
#                                                                                        #
# All rights reserved.                                                                   #
#                                                                                        #
# Redistribution and use in source and binary forms, with or without modification, are   #
# permitted provided that the following conditions are met:                              #
#                                                                                        #
# 1. Redistributions of source code must retain the above copyright notice, this list    #
#    of conditions and the following disclaimer.                                         #
#                                                                                        #
# 2. Redistributions in binary form must reproduce the above copyright notice, this      #
#    list of conditions and the following disclaimer in the documentation and/or other   #
#    materials provided with the distribution.                                           #
#                                                                                        #
# 3. Neither the name of the copyright holder nor the names of its contributors may be   #
#    used to endorse or promote products derived from this software without specific     #
#    prior written permission.                                                           #
#                                                                                        #
# THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY    #
# EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES   #
# OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT    #
# SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,         #
# INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED   #
# TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR     #
# BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN       #
# CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN     #
# ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH    #
# DAMAGE.                                                                                #
#                                                                                        #
##########################################################################################

# The resources contain the JSON schemas that the loaded configuration files are checked
# against
set(RESOURCE_FILES "")
qt_add_resources(RESOURCE_FILES ${CMAKE_SOURCE_DIR}/resources/resources.qrc)

set(CTROLL_FILES
  clusterconnectionhandler.cpp
  clusterconnectionhandler.h
  clusterwidget.cpp
  clusterwidget.h
  color.cpp
  color.h
  configuration.cpp
  configuration.h
  database.cpp
  database.h
  favoriteswidget.cpp
  favoriteswidget.h
  logwidget.cpp
  logwidget.h
  mainwindow.cpp
  mainwindow.h
  process.cpp
  process.h
  processwidget.cpp
  processwidget.h
  programwidget.cpp
  programwidget.h
  restconnectionhandler.cpp
  restconnectionhandler.h
  settingswidget.cpp
  settingswidget.h
)
list(TRANSFORM CTROLL_FILES PREPEND "${PROJECT_SOURCE_DIR}/src/ctroll/")

set(TRAY_FILES
  centralwidget.cpp
  centralwidget.h
  configuration.cpp
  configuration.h
  mainwindow.cpp
  mainwindow.h
  outputdecoder.cpp
  outputdecoder.h
  processhandler.cpp
  processhandler.h
  processtree.cpp
  processtree.h
  sockethandler.cpp
  sockethandler.h
)
list(TRANSFORM TRAY_FILES PREPEND "${PROJECT_SOURCE_DIR}/src/tray/")

set(MOC_FILES "")
qt_wrap_cpp(MOC_FILES
  ${PROJECT_SOURCE_DIR}/src/ctroll/clusterconnectionhandler.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/clusterwidget.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/favoriteswidget.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/mainwindow.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/processwidget.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/programwidget.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/restconnectionhandler.h
  ${PROJECT_SOURCE_DIR}/src/ctroll/settingswidget.h
  ${PROJECT_SOURCE_DIR}/src/tray/centralwidget.h
  ${PROJECT_SOURCE_DIR}/src/tray/mainwindow.h
  ${PROJECT_SOURCE_DIR}/src/tray/processhandler.h
  ${PROJECT_SOURCE_DIR}/src/tray/sockethandler.h
)

add_executable(UnitTest
  main.cpp
  ${RESOURCE_FILES}
  ${CTROLL_FILES}
  ${TRAY_FILES}
  ${MOC_FILES}

  # Configurations
  test_addressallowlist.cpp
  test_cluster.cpp
  test_cluster_examples.cpp
  test_node.cpp
  test_node_examples.cpp
  test_program.cpp
  test_program_examples.cpp
  test_program_lua.cpp
  test_programtemplates.cpp

  # Messages
  test_erroroccurredmessage.cpp
  test_exitcommandmessage.cpp
  test_invalidauthmessage.cpp
  test_killallmessage.cpp
  test_killtraymessage.cpp
  test_message.cpp
  test_processoutputmessage.cpp
  test_processstatusmessage.cpp
  test_restartnodemessage.cpp
  test_shutdownnodemessage.cpp
  test_startcommandmessage.cpp
  test_trayconnectedmessage.cpp
  test_traystatusmessage.cpp

  # Communication
  test_jsonsocket.cpp
  test_messageframer.cpp

  # Logging
  test_logging.cpp

  # C-Troll
  test_database.cpp
  test_restconnectionhandler.cpp

  # Tray
  test_outputdecoder.cpp
  test_processhandler.cpp

  # Test infrastructure
  test_testhelper.cpp
)
# The headers of the applications are included with the name of their folder, such as
# "ctroll/database.h", as both applications have headers with the same names and some of
# them have the same name as system headers, for example "process.h"
target_include_directories(UnitTest PRIVATE "${PROJECT_SOURCE_DIR}/src")
target_link_libraries(
  UnitTest
  PRIVATE
    common Qt6::Core Qt6::Gui Qt6::HttpServer Qt6::Widgets Qt6::Network Catch2::Catch2
    httplib::httplib Ws2_32
)
target_compile_definitions(UnitTest PRIVATE
  EXAMPLE_DIR="${PROJECT_SOURCE_DIR}/example"
  TEST_HELPER="$<TARGET_FILE:TestHelper>"
)
qt_disable_unicode_defines(UnitTest)

# The tests run on the offscreen platform so that they don't need a desktop to show the
# user interface on
copy_qt_plugins(UnitTest Qt6::QOffscreenIntegrationPlugin "platforms")

# A small program with a predictable behavior that the tests can start as a process
add_executable(TestHelper helper/testhelper.cpp)
target_link_libraries(TestHelper PRIVATE project_options)
add_dependencies(UnitTest TestHelper)

# Every test case is registered as a separate test with CTest. The list of test cases is
# determined when the tests are run, rather than after every build
include(Catch)
catch_discover_tests(UnitTest DISCOVERY_MODE PRE_TEST)
