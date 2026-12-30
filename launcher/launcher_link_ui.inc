    if(button(Tr("Connect in room graph..."),door.exit>=0 && door.step>0)) {
      roomLinks_={};
      roomLinks_.source=d.index;
      roomLinks_.open=true;
    }
