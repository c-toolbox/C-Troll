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

add_executable(UnitTest
  ${RESOURCE_FILES}

  # Configurations
  test_addressallowlist.cpp
  test_cluster.cpp
  test_cluster_examples.cpp
  test_node.cpp
  test_node_examples.cpp
  test_program.cpp
  test_program_examples.cpp
  test_program_lua.cpp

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
)
target_link_libraries(UnitTest PUBLIC common Catch2::Catch2WithMain)
target_compile_definitions(UnitTest PRIVATE EXAMPLE_DIR="${PROJECT_SOURCE_DIR}/example")
