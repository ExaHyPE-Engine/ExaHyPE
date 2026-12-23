// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#pragma once

#include <mpi.h>

namespace tarch::mpi {
  int barrier(MPI_Comm communicator, std::source_location location = std::source_location::current());

  int allreduce(
    const void*          sendBuffer,
    void*                receiveBuffer,
    int                  count,
    MPI_Datatype         datatype,
    MPI_Op               operation,
    MPI_Comm             communicator,
    std::source_location location = std::source_location::current()
  );

  int allgather(
    const void*          sendBuffer,
    int                  sendCount,
    MPI_Datatype         sendDatatype,
    void*                receiveBuffer,
    int                  receiveCount,
    MPI_Datatype         receiveDatatype,
    MPI_Comm             communicator,
    std::source_location location = std::source_location::current()
  );

  int allgatherv(
    const void*          sendBuffer,
    int                  sendCount,
    MPI_Datatype         sendDatatype,
    void*                receiveBuffer,
    const int*           receiveCounts,
    const int*           receiveDisplacements,
    MPI_Datatype         receiveDatatype,
    MPI_Comm             communicator,
    std::source_location location = std::source_location::current()
  );

  int scan(
    const void*          sendBuffer,
    void*                receiveBuffer,
    int                  count,
    MPI_Datatype         datatype,
    MPI_Op               operation,
    MPI_Comm             communicator,
    std::source_location location = std::source_location::current()
  );
} // namespace tarch::mpi
