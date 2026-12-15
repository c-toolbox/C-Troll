/*****************************************************************************************
 *                                                                                       *
 * Copyright (c) 2016-2026                                                               *
 * Alexander Bock                                                                        *
 *                                                                                       *
 * All rights reserved.                                                                  *
 *                                                                                       *
 * Redistribution and use in source and binary forms, with or without modification, are  *
 * permitted provided that the following conditions are met:                             *
 *                                                                                       *
 * 1. Redistributions of source code must retain the above copyright notice, this list   *
 *    of conditions and the following disclaimer.                                        *
 *                                                                                       *
 * 2. Redistributions in binary form must reproduce the above copyright notice, this     *
 *    list of conditions and the following disclaimer in the documentation and/or other  *
 *    materials provided with the distribution.                                          *
 *                                                                                       *
 * 3. Neither the name of the copyright holder nor the names of its contributors may be  *
 *    used to endorse or promote products derived from this software without specific    *
 *    prior written permission.                                                          *
 *                                                                                       *
 * THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY   *
 * EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES  *
 * OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT   *
 * SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT,        *
 * INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED  *
 * TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR    *
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN      *
 * CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN    *
 * ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH   *
 * DAMAGE.                                                                               *
 *                                                                                       *
 ****************************************************************************************/

#ifndef __TRAY__PROCESSTREE_H__
#define __TRAY__PROCESSTREE_H__

#include <QtGlobal>
#include <memory>

class QProcess;

namespace tray {

/**
 * A process together with all processes that it starts, and that those start in turn.
 * Programs are often started by a launcher, such as a batch file, that in turn starts the
 * actual application. Ending only the launcher would leave the application running, so
 * the processes of a tree are ended together.
 *
 * Copies of this object refer to the same tree. The processes of the tree continue to run
 * when the last copy is destroyed.
 */
class ProcessTree {
public:
    /**
     * Creates an empty tree that does not contain any processes.
     */
    ProcessTree() = default;

    /**
     * Creates a tree with the process that the \p process starts next as its root. That
     * process has to be started after this constructor returns.
     */
    explicit ProcessTree(QProcess& process);

    /**
     * Returns whether any process of the tree is still running.
     */
    bool isRunning() const;

    /**
     * Asks the processes of the tree to close their windows, other than the process with
     * the provided \p excludedProcessId. Processes without a window ignore this request.
     */
    void close(qint64 excludedProcessId) const;

    /**
     * Terminates every process of the tree. The processes end shortly after this function
     * returns.
     */
    void kill() const;

private:
    struct Job;
    std::shared_ptr<Job> _job;
};

} // namespace tray

#endif // __TRAY__PROCESSTREE_H__
