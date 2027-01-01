// This file is part of the ExaHyPE2 project. For conditions of distribution and
// use, please see the copyright notice at www.peano-framework.org
#include "FacePlotter.h"

exahype2::plotter::FacePlotter::FacePlotter(std::string fileName, std::vector<exahype2::plotter::DataField> fields) :
  _fileName(std::move(fileName)),
  _fields(std::move(fields)) {
  ASSERTION(not _fileName.empty());
}

std::vector<int>
exahype2::plotter::FacePlotter::getPlottedFaces(const peano4::CellConnectivity& cellConnectivity) {
  std::vector<int> faces;
  for (const auto adjacency : {peano4::Adjacency::Local, peano4::Adjacency::Remote}) {
    for (const auto kind : {peano4::FaceKind::Interior, peano4::FaceKind::Boundary, peano4::FaceKind::Hanging}) {
      for (const int face : cellConnectivity.getFaces(adjacency, kind)) {
        const bool lowerCellLocal  = cellConnectivity.getFaceCell(face, 0) >= 0;
        const bool upperCellLocal  = cellConnectivity.getFaceCell(face, 1) >= 0;
        const bool lowerCellRemote = kind == peano4::FaceKind::Interior and adjacency == peano4::Adjacency::Remote;
        // Leaves a face on a rank boundary to the rank of its lower cell, because both ranks would otherwise write it.
        if (lowerCellLocal or (upperCellLocal and not lowerCellRemote)) {
          faces.push_back(face);
        }
      }
    }
  }
  std::sort(faces.begin(), faces.end());
  return faces;
}
