
using namespace hypr_edgehover;
static void reset(EdgeHover& e) {
 input=FakeInput{};seat=FakeSeat{};remote=false;full=false;Pointer::Cursor::overrideController->edge=false;Pointer::Cursor::overrideController->other=false;PROTO::inputCapture->active=false;lock.locked=false;
 fallthrough=0;modalBlocking=1;cfg=RuntimeConfig{};cfg.followMouse=1;
 cfg.zones={parseZones("0-100"),parseZones("0-100"),parseZones("0-100"),parseZones("0-100")};
 mon->m_activeSpecialWorkspace.reset();Desktop::focusState()->current.reset();
 Desktop::focusState()->rawCalls=Desktop::focusState()->fullCalls=0;
 Desktop::viewState()->data.clear();stockHit={};upperLayerHit.reset();lowerLayerHit.reset();e.clearStickAndSynthetic();
}
static PHLWINDOW addWindow(double x, PHLWORKSPACE ws) {
 auto w=std::make_shared<FakeWindow>();w->pos.x=x;w->m_monitor=mon;w->m_workspace=ws;
 Desktop::viewState()->data.push_back(w);return w;
}
static void move(EdgeHover& e) {Event::SCallbackInfo info;e.handleMouseMove({1,400},info);}
static void layerNamespaceCases(EdgeHover& e) {
 struct Case {const char* allow;const char* exclude;bool forwards;};
 for(bool upper : {true,false}) {
  reset(e);auto target=addWindow(100,mon->m_activeWorkspace);
  auto layer=std::make_shared<FakeLayer>();layer->m_namespace="dock";
  (upper?upperLayerHit:lowerLayerHit)=layer;
  // Keep the same owner to exercise cache refresh and clearing a stale target.
  for(const auto& c : std::array{
   Case{"","",true},
   Case{"","dock",false},
   Case{"","bar",true},
   Case{"dock","dock",false},
   Case{"dock","",true},
   Case{"bar","",false},
   Case{""," bar, dock , ,",false},
   Case{"","Dock",true},
   Case{"","dock-extra",true},
   Case{" bar, dock ","",true},
   Case{"Dock","",false},
  }) {
   cfg.layerNamespaces=cachedStringList(c.allow,false,e.m_layerNamespacesCache);
   cfg.layerNamespacesExclude=cachedStringList(c.exclude,false,e.m_layerNamespacesExcludeCache);
   int motions=seat.motions;
   Event::SCallbackInfo info;e.handleMouseMove({1,400},info);
   assert(info.cancelled==c.forwards && e.m_synthetic.active==c.forwards);
   if(c.forwards) {
    assert(e.m_synthetic.source==SyntheticSource::Layer && e.m_synthetic.target.lock()==target);
    assert(seat.pointer==target->surf->data && seat.motions==motions+1);
   } else {
    assert(e.m_synthetic.target.expired() && e.m_synthetic.surface.expired() && seat.motions==motions);
   }
  }
 }
 std::cout<<"layer namespaces: defaults, exclusion precedence, allow-list, trimming and exact case-sensitive matching on upper/lower layers PASS\n";
}
static void fullscreenFocusCase(EdgeHover& e) {
 reset(e);
 auto target=addWindow(100,mon->m_activeWorkspace);
 // Exercise delivery directly, as with a pinned target whose workspace
 // entered fullscreen after selection. Focus must avoid the full-focus path.
 full=true;
 assert(e.deliverSyntheticMotion(target,{101,400},cfg,SyntheticSource::Gap));
 assert(Desktop::focusState()->current==target);
 assert(Desktop::focusState()->rawCalls==1&&Desktop::focusState()->fullCalls==0);
 assert(full);
 // Delivery must still reject newly blocked targets before focusing them.
 target->m_xdgSurface->m_toplevel->modal=true;
 assert(!e.deliverSyntheticMotion(target,{101,400},cfg,SyntheticSource::Gap));
 target->m_xdgSurface->m_toplevel->modal=false;
 mon->m_activeSpecialWorkspace=std::make_shared<FakeWorkspace>();
 assert(!e.deliverSyntheticMotion(target,{101,400},cfg,SyntheticSource::Gap));
 assert(Desktop::focusState()->rawCalls==1&&Desktop::focusState()->fullCalls==0);
 std::cout<<"keyboard focus: raw path with fullscreen, special/modal delivery gates retained PASS\n";
}
static EdgeHover* owner;
static PHLWINDOW native;
static int stockButtons=0, nestedMoves=0;
static bool allowClick=false;
static void stockMove() {
 Event::SCallbackInfo info;owner->handleMouseMove({1,400},info);++nestedMoves;
 if (!info.cancelled) seat.setPointerFocus(native->surf->data,{});
}
static void stockButton(IPointer::SButtonEvent event) {
 Event::SCallbackInfo info;owner->handleMouseButton(event,info);assert(!info.cancelled);
 // A slow click leaves keyboard focus synthetic after simulateMouseMovement.
 // Stock may refocus multiple times before finally delivering this button.
 if(event.state==WL_POINTER_BUTTON_STATE_PRESSED) {
 input.held=allowClick;
 stockMove();stockMove();
 assert(seat.pointer==(allowClick?owner->m_synthetic.target.lock():native)->surf->data);
 }
 ++stockButtons;
}
static void buttonCases(EdgeHover& e) {
 reset(e);owner=&e;native=std::make_shared<FakeWindow>();
 auto target=addWindow(100,mon->m_activeWorkspace);
 e.m_synthetic={true,SyntheticSource::Overhang,target};seat.setPointerFocus(target->surf->data,{});
 cfg.overhangPass.click=false;simulation=stockMove;
 stockButton({272,1});
 assert(stockButtons==1&&nestedMoves==3&&e.m_buttonBypass&&!e.m_synthetic.active);
 assert(e.m_buttonBypassIdle);
 // Even extra synchronous motions cannot consume the button barrier.
 stockMove();assert(seat.pointer==native->surf->data&&e.m_buttonBypass);
 wl_event_loop_dispatch_idle(wl_display_get_event_loop(compositor.m_wlDisplay));
 assert(!e.m_buttonBypass&&!e.m_buttonBypassIdle);
 // The next physical motion can synthesize again: bypass cannot leak.
 move(e);assert(e.m_synthetic.active&&seat.pointer==target->surf->data);
 allowClick=true;
 stockButton({272,1});input.held=true;
 assert(e.m_stickButtons&&stockButtons==2&&!e.m_buttonBypass);
 stockButton({272,0});input.held=false;
 assert(!e.m_stickButtons&&stockButtons==3);
 // Multiple presses before idle share one source. Destroying the owner
 // cancels it; dispatching the loop afterwards must not touch freed state.
 auto temporary=std::make_unique<EdgeHover>(nullptr);owner=temporary.get();
 temporary->m_synthetic={true,SyntheticSource::Overhang,target};cfg.overhangPass.click=false;allowClick=false;
 Event::SCallbackInfo info;temporary->handleMouseButton({272,1},info);
 auto* idle=temporary->m_buttonBypassIdle;assert(idle);
 temporary->m_synthetic={true,SyntheticSource::Overhang,target};
 temporary->handleMouseButton({273,1},info);assert(temporary->m_buttonBypassIdle==idle);
 temporary.reset();owner=nullptr;simulation={};
 wl_event_loop_dispatch_idle(wl_display_get_event_loop(compositor.m_wlDisplay));
 // If no idle cleanup can be scheduled, the press must not reach stale focus.
 auto* display=compositor.m_wlDisplay;compositor.m_wlDisplay=nullptr;
 e.m_synthetic={true,SyntheticSource::Overhang,target};
 Event::SCallbackInfo failed;e.handleMouseButton({272,1},failed);
 assert(failed.cancelled&&!e.m_buttonBypass&&!e.m_buttonBypassIdle);
 compositor.m_wlDisplay=display;
 std::cout<<"button: repeated refocus, idle release, click enabled and destruction cancellation PASS\n";
}
static void backendCases(EdgeHover& e) {
 reset(e);
 auto target=addWindow(100,mon->m_activeWorkspace);
 target->m_isMapped=false;move(e);assert(!e.m_synthetic.active);
 target->m_isMapped=true;target->m_X11ShouldntFocus=true;
 move(e);assert(!e.m_synthetic.active);
 target->m_X11ShouldntFocus=false;input.m_exclusiveKeyboardLSes.push_back(1);
 move(e);assert(!e.m_synthetic.active);
 input.m_exclusiveKeyboardLSes.clear();move(e);
 assert(e.m_synthetic.target.lock()==target);
 target->m_isX11=true;target->m_X11SurfaceScaledBy=2;
 assert(e.deliverSyntheticMotion(target,{120,420},cfg,SyntheticSource::Gap));
 assert(seat.lastMotion.x==40&&seat.lastMotion.y==640);
 // Keep coverage of the released-header modal fallback retained from main.
 struct LegacyWindow {bool m_isX11=false;SP<FakeXdg> m_xdgSurface=std::make_shared<FakeXdg>();};
 auto legacy=std::make_shared<LegacyWindow>();
 legacy->m_xdgSurface->m_toplevel->modal=true;
 assert(shadowedByModal(legacy));
 legacy->m_isX11=true;assert(!shadowedByModal(legacy));
 legacy->m_isX11=false;modalBlocking=0;assert(!shadowedByModal(legacy));
 modalBlocking=1;legacy->m_xdgSurface.reset();assert(!shadowedByModal(legacy));
 std::cout<<"backend: mapped/focus/layer gates, X11 buffer coordinates and legacy modal fallback PASS\n";
}
static void staleHoverCases(EdgeHover& e) {
 // The stock move bus deduplicates against the last accepted position.
 auto physicalMove = [&](double x) {
  input.cursor = {x,400};
  if (input.m_lastCursorPosFloored.x == x)
   return;
  Event::SCallbackInfo info;
  e.handleMouseMove(input.cursor,info);
  if (!info.cancelled) {
   input.m_lastCursorPosFloored = input.cursor;
   seat.setPointerFocus(nullptr,{});
  }
 };
 reset(e);addWindow(100,mon->m_activeWorkspace);cfg.maxDistance=2;
 physicalMove(3);physicalMove(1);assert(e.m_synthetic.active);
 physicalMove(3);assert(!e.m_synthetic.active&&!seat.pointer);
 for (bool button : {true,false}) {
  physicalMove(1);assert(e.m_synthetic.active);
  input.cursor={3,400}; // Change coordinates without a move event.
  simulation=[&] {
   Event::SCallbackInfo info;e.handleMouseMove(input.cursor,info);
   assert(!info.cancelled);seat.setPointerFocus(nullptr,{});
  };
  Event::SCallbackInfo info;
  if (button)
   e.handleMouseButton({272,1},info);
  else
   e.handleMouseAxis({},info);
  assert(!info.cancelled&&!e.m_stickButtons&&!e.m_synthetic.active&&!seat.pointer);
  wl_event_loop_dispatch_idle(wl_display_get_event_loop(compositor.m_wlDisplay));
 }
 simulation={};
 std::cout<<"stale hover: stock dedup and button/axis revalidation PASS\n";
}
static void reviewCases(EdgeHover& e, const std::string& name);
int main(int argc, char** argv) {
 std::signal(SIGABRT, [](int){std::_Exit(86);});
 if(argc==2){EdgeHover e{nullptr};reviewCases(e,argv[1]);wl_display_destroy(compositor.m_wlDisplay);compositor.m_wlDisplay=nullptr;return 0;}
 EdgeHover e{nullptr};reset(e);
 auto normal=addWindow(100,mon->m_activeWorkspace);
 mon->m_activeSpecialWorkspace=std::make_shared<FakeWorkspace>();
 auto special=addWindow(400,mon->m_activeSpecialWorkspace);
 move(e);assert(e.m_synthetic.target.lock()==special);
 assert(Desktop::focusState()->current==special);
 assert(Desktop::focusState()->rawCalls>0&&Desktop::focusState()->fullCalls==0);
 fallthrough=1;move(e);assert(e.m_synthetic.target.lock()==normal);
 mon->m_activeSpecialWorkspace.reset();fallthrough=0;move(e);
 assert(e.m_synthetic.target.lock()==normal);
 std::cout<<"special workspace: blocking, fallthrough, and ordinary workspace PASS\n";
 reset(e);normal=addWindow(100,mon->m_activeWorkspace);
 auto child=addWindow(400,mon->m_activeWorkspace);
 normal->m_xdgSurface->m_toplevel->modal=true;
 move(e);assert(e.m_synthetic.target.lock()==child);
 modalBlocking=0;move(e);assert(e.m_synthetic.target.lock()==normal);
 modalBlocking=1;normal->m_isX11=true;move(e);
 assert(e.m_synthetic.target.lock()==normal);
 std::cout<<"modal parent: Wayland blocked, disabled setting and X11 allowed PASS\n";
 // Pinned targets must obey changes made after the press too.
 reset(e);normal=addWindow(100,mon->m_activeWorkspace);move(e);
 Event::SCallbackInfo info;e.handleMouseButton({272,1},info);input.held=true;
 assert(e.m_stickButtons);
 mon->m_activeSpecialWorkspace=std::make_shared<FakeWorkspace>();move(e);
 assert(!e.m_synthetic.active&&!e.m_stickButtons);
 reset(e);normal=addWindow(100,mon->m_activeWorkspace);move(e);
 e.handleMouseButton({272,1},info);input.held=true;
 normal->m_xdgSurface->m_toplevel->modal=true;move(e);
 assert(!e.m_synthetic.active&&!e.m_stickButtons);
 std::cout<<"sticky targets: recheck special/modal input blocking PASS\n";
 backendCases(e);
 layerNamespaceCases(e);
 fullscreenFocusCase(e);
 buttonCases(e);
 staleHoverCases(e);
 reviewCases(e, "all");
 wl_display_destroy(compositor.m_wlDisplay);compositor.m_wlDisplay=nullptr;
}
