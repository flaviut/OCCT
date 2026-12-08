#include <Interface_Check.hxx>
#include <Interface_EntityIterator.hxx>
#include <Interface_GeneralLib.hxx>
#include <Interface_GeneralModule.hxx>
#include <Interface_ReportEntity.hxx>
#include <Interface_ShareTool.hxx>
#include <NCollection_HArray1.hxx>
#include <STEPControl_Controller.hxx>
#include <Standard_Failure.hxx>
#include <StepAP214_Protocol.hxx>
#include <StepData_StepModel.hxx>
#include <StepShape_EdgeCurve.hxx>
#include <StepShape_EdgeLoop.hxx>
#include <StepShape_OrientedEdge.hxx>
#include <StepShape_Vertex.hxx>

#include <cassert>
#include <iostream>

class CustomModule : public Interface_GeneralModule
{
public:
  void FillSharedCase(int, const occ::handle<Standard_Transient>&,
                      Interface_EntityIterator&) const override {}
  void FillShared(const occ::handle<Interface_InterfaceModel>& theModel, int,
                  const occ::handle<Standard_Transient>& theEntity,
                  Interface_EntityIterator& theIter) const override
  {
    if (theEntity != theModel->Value(1))
      theIter.AddItem(theModel->Value(1));
  }
  void CheckCase(int, const occ::handle<Standard_Transient>&, const Interface_ShareTool&,
                 occ::handle<Interface_Check>&) const override {}
  bool NewVoid(int, occ::handle<Standard_Transient>&) const override { return false; }
  void CopyCase(int, const occ::handle<Standard_Transient>&,
                const occ::handle<Standard_Transient>&, Interface_CopyTool&) const override {}
};

struct CustomProtocol : StepAP214_Protocol
{
  DEFINE_STANDARD_RTTI_INLINE(CustomProtocol, StepAP214_Protocol)
};

using Edges = NCollection_HArray1<occ::handle<StepShape_OrientedEdge>>;

int main()
{
  STEPControl_Controller::Init();
  const occ::handle<StepData_StepModel> aModel = new StepData_StepModel;
  aModel->SetProtocol(new StepAP214_Protocol);
  const occ::handle<StepShape_EdgeCurve> aCurve = new StepShape_EdgeCurve;
  const occ::handle<StepShape_OrientedEdge> anEdge = new StepShape_OrientedEdge;
  const occ::handle<StepShape_EdgeLoop> aLoop = new StepShape_EdgeLoop;
  const occ::handle<StepShape_Vertex> aVertex = new StepShape_Vertex;
  aModel->AddEntity(aCurve);
  aModel->AddEntity(anEdge);
  aModel->AddEntity(aLoop);
  aModel->AddEntity(aVertex);
  Interface_ShareTool aShares(aModel);
  auto expect = [&](const auto& aNode, bool theResult) {
    assert(aShares.IsShared(aNode) == theResult);
    assert((aShares.Shareds(aNode).NbEntities() != 0) == theResult);
  };
  expect(aCurve, false);
  expect(anEdge, false);
  expect(aLoop, false);
  expect(occ::handle<Standard_Transient>(), false);
  aCurve->SetEdgeEnd(aVertex);
  anEdge->SetEdgeElement(aCurve);
  const occ::handle<Edges> aList = new Edges(1, 3);
  aList->SetValue(3, anEdge);
  aLoop->SetEdgeList(aList);
  expect(aCurve, true);
  expect(anEdge, true);
  expect(aLoop, true);
  const occ::handle<Interface_ReportEntity> aReport = new Interface_ReportEntity(new Interface_Check, aCurve);
  aReport->SetContent(aVertex);
  aModel->SetReportEntity(1, aReport);
  expect(aCurve, false);
  const occ::handle<CustomProtocol> aProtocol = new CustomProtocol;
  Interface_GeneralLib::SetGlobal(new CustomModule, aProtocol);
  aModel->SetProtocol(aProtocol);
  expect(aCurve, true);
  aModel->ClearReportEntity(1);
  expect(aCurve, false);
  anEdge->SetEdgeElement(nullptr);
  expect(anEdge, true);
  std::cout << "Absent shares, null slots, report replacement and custom dispatch matched\n";
}
