// SPDX-FileCopyrightText: ExaHyPE Team <https://exahype.org>
// SPDX-License-Identifier: BSD-3-Clause
#include "FacePlotter.h"

exahype::plotter::FacePlotter::FacePlotter(std::string filename, std::vector<exahype::plotter::DataField> fields) :
  _filename(std::move(filename)),
  _fields(std::move(fields)) {
  ASSERTION(not _filename.empty());
}

/**
 * Returns the sorted faces this rank writes. The rank of the lower cell writes a face. The rank of
 * the upper cell writes every face except an interior face at a rank boundary.
 */
std::vector<int>
exahype::plotter::FacePlotter::getPlottedFaces(const peano::CellConnectivity& cellConnectivity) {
  std::vector<int> faces;
  for (const auto adjacency : {peano::Adjacency::Local, peano::Adjacency::Remote}) {
    for (const auto kind : {peano::FaceKind::Interior, peano::FaceKind::Boundary, peano::FaceKind::Hanging}) {
      for (const int face : cellConnectivity.getFaces(adjacency, kind)) {
        const bool lowerCellLocal  = cellConnectivity.getFaceCell(face, 0) >= 0;
        const bool upperCellLocal  = cellConnectivity.getFaceCell(face, 1) >= 0;
        const bool lowerCellRemote = kind == peano::FaceKind::Interior and adjacency == peano::Adjacency::Remote;
        if (lowerCellLocal or (upperCellLocal and not lowerCellRemote)) {
          faces.push_back(face);
        }
      }
    }
  }
  std::sort(faces.begin(), faces.end());
  return faces;
}
