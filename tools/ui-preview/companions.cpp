// Host-only fixture. Include the actual internal layout and update functions.
#include "opencode.cpp"
#include <cassert>

Adafruit_ST7789 tft;
uint32_t clockMs;
using S = buddy::BuddyState;

void capture(const char* name) {
  FILE* out = fopen(name,"wb");
  assert(out);
  fprintf(out,"P6\n320 240\n255\n");
  for (int i=0;i<320*240;i++) {
    uint16_t c = tft.getBuffer()[i];
    fputc((c>>11)*255/31,out);
    fputc(((c>>5)&63)*255/63,out);
    fputc((c&31)*255/31,out);
  }
  fclose(out);
}

int main() {
  buddy::StateManager model;
  model.begin(0);
  model.setMock(true);
  auto& metrics = model.mutableMetrics();
  metrics.elapsedKnown = metrics.tokens.totalKnown = metrics.sessionsKnown = true;
  metrics.elapsedSeconds = 132;
  metrics.tokens.total = 14400;
  metrics.activeSessions = 1;
  metrics.tools.known = metrics.tools.success = 7;
  buddy::SessionBoard board;
  board.known = board.totalKnown = true;
  board.focus = 0;
  board.clients = 1;
  const S poses[] = {S::Generating,S::Thinking,S::Success,S::Offline};
  for (int i=0;i<4;i++) {
    auto& row = board.rows[i];
    snprintf(row.alias,sizeof row.alias,"S%02d",i+1);
    strcpy(row.model,i ? "Model B" : "Model A");
    row.inputKnown = row.outputKnown = true;
    row.input = 12500;
    row.output = 1900;
    row.status = poses[i];
  }
  const char* names[] = {"single","dual","triple","quad"};
  for (int count=1;count<=4;count++) {
    board.count = board.active = board.total = count;
    model.setSessions(board);
    model.setState(poses[0],0);
    multi.reset();
    multi.update(0,model,true,false,1);
    animation.begin(0);
    clockMs = 0;
    if (count==1) {
      beginFullScreen();
      updateFullScreen(0,model,true);
    } else beginMultiGrid();
    clockMs = 320;
    multi.update(clockMs,model,true,false,1);
    if (count==1) updateFullScreen(clockMs,model,true);
    else updateMultiGrid(clockMs);
    capture(names[count-1]);
  }
  assert(desiredView() == BuddyViewMode::MultiGrid);
  multi.select("S03");
  updateExpanded(clockMs,model,true);
  capture("expanded");
  multi.clearSelection();
  beginMultiGrid();
  for (int i=0;i<150;++i) {
    clockMs = 400+i*80;
    for (int j=0;j<4;j++) {
      const S scenes[][4] = {
        {S::Working,S::Thinking,S::Success,S::Offline},
        {S::Generating,S::PermissionRequired,S::Error,S::UserInputRequired},
        {S::Compacting,S::Retrying,S::Idle,S::Interrupted},
        {S::Idle,S::Idle,S::Working,S::Generating}
      };
      board.rows[j].status = scenes[i/38][j];
    }
    model.setSessions(board);
    multi.update(clockMs,model,true,false,1);
    updateMultiGrid(clockMs);
    char file[32];
    snprintf(file,sizeof file,"frame%03d",i);
    capture(file);
  }
  for (int group=0;group<3;group++) {
    for (int i=0;i<4;i++) board.rows[i].status = S(group*4+i);
    model.setSessions(board);
    multi.update(clockMs,model,true,false,1);
    clockMs += 460;
    multi.update(clockMs,model,true,false,1);
    updateMultiGrid(clockMs);
    capture(group==0?"a":group==1?"b":"c");
  }
  for (auto& row : board.rows) row.disconnected = true;
  board.active = board.clients = 0;
  model.setSessions(board);
  multi.update(++clockMs,model,true,false,1);
  assert(desiredView() == BuddyViewMode::Waiting);
  drawWaiting();
  drawModeBadge();
  capture("waiting");
  board.rows[1].disconnected = false;
  board.rows[1].status = S::Idle;
  model.setSessions(board);
  multi.update(++clockMs,model,true,false,1);
  assert(desiredView() == BuddyViewMode::FullScreen && multi.info(0).colorIndex == 1);
}
