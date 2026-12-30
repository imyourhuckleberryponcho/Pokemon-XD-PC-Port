static int TestEyedropper() {
  Design design;
  design.Start();
  engine::rooms::RecipePiece piece;
  piece.gltf="parts/test.glb";
  piece.at[0]=-20;piece.at[1]=4.5f;piece.at[2]=15;
  piece.turn=-42.5f;piece.scale=2.25f;piece.collide="mesh";piece.height=7;
  piece.scroll.push_back({"water",{.125f,-.25f}});
  design.room.pieces.push_back(piece);
  CHECK(!design.PickBrush(-1) && !design.PickBrush(1) && !design.PickBrush(0))
  design.parts[piece.gltf]={1};
  CHECK(design.PickBrush(0) && design.tool==Design::Place && design.brush.Custom())
  CHECK(design.undo.empty() && design.PlacementTurn()==piece.turn)
  design.Click({0,0});
  CHECK(design.room.pieces.size()==2)
  const auto& copy=design.room.pieces.back();
  CHECK(copy.gltf==piece.gltf && copy.at[0]==0 && copy.at[1]==piece.at[1] && copy.at[2]==0)
  CHECK(copy.turn==piece.turn && copy.scale==piece.scale && copy.collide==piece.collide && copy.height==piece.height)
  CHECK(copy.scroll==piece.scroll)
  CHECK(design.PickBrush(0))
  design.Rotate();design.Click({20,10});
  CHECK(design.room.pieces.back().turn==47.5f)
  design.Use({"M3_houseD_1F",0,32},0);
  CHECK(!design.pickedBrush && design.PlacementTurn()==0)
  design.History(true);
  CHECK(design.room.pieces.size()==2)
  auto trim=design.SurfaceAsset(2);
  CHECK(trim && trim->crop[0]==.5f && trim->source=="M3_houseA_1F")
  CHECK(!design.SurfaceAsset(4) && !design.CopySurface(4,0) && !design.CopySurface(2,2))
  CHECK(design.CopySurface(2,4) && design.room.shape.ceilingSurface=="ceiling")
  auto ceiling=design.SurfaceAsset(4);
  CHECK(ceiling && ceiling->Key()==trim->Key() && ceiling->crop==trim->crop)
  const auto& surface=design.room.shape.surfaces.back();
  CHECK(surface.hasSize && surface.size[1]==2.f && surface.hasColor && surface.color[0]==153.f && surface.turn)
  design.History(true);
  CHECK(!design.SurfaceAsset(4))
  return 0;
}
