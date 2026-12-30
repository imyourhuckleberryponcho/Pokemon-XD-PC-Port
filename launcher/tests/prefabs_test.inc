static int TestFurniturePrefabs(const Path& settings) {
  Design source;
  source.Start(2);
  source.SelectPiece(0);
  auto imported=source.room.pieces[1];
  imported.from.clear();
  imported.gltf="parts/studio_fixture.glb";
  imported.at[1]=3;
  imported.turn=-25;
  imported.scale=1.5f;
  imported.collide="mesh";
  imported.scroll={{"water",{.5f,0}}};
  source.room.pieces[1]=imported;
  source.parts[imported.gltf]={1,2,3};
  source.SelectPiece(1,true);
  CHECK(!source.SavePrefab(settings,"../outside"))
  CHECK(source.SavePrefab(settings,"Book nooks"))
  CHECK(!source.SavePrefab(settings,"Book nooks"))
  CHECK(FurniturePrefab::List(settings)==std::vector<std::string>{"Book nooks"})
  CHECK(source.undo.empty() && source.SelectionSize()==2)

  Design target;
  target.Start();
  CHECK(target.ChoosePrefab(settings,"Book nooks"))
  CHECK(!target.PlacePrefab({-38,0}) && target.room.pieces.empty() && target.undo.empty())
  target.Rotate();
  CHECK(target.PlacePrefab({0,0}) && target.PlacePrefab({14,-12}))
  CHECK(target.room.pieces.size()==4 && target.undo.size()==2)
  CHECK(target.room.pieces[0].at[0]==0 && target.room.pieces[0].at[2]==20)
  const auto& copy=target.room.pieces[1];
  CHECK(copy.gltf==imported.gltf && copy.at[1]==3 && copy.turn==65 && copy.scroll==imported.scroll)
  CHECK(copy.scale==imported.scale && copy.collide==imported.collide)
  CHECK(target.parts.at(imported.gltf)==source.parts.at(imported.gltf))
  target.History(true);
  CHECK(target.room.pieces.size()==2)
  target.History(false);
  CHECK(target.room.pieces.size()==4)
  return 0;
}
