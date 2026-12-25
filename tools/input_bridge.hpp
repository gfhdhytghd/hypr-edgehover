
namespace hypr_edgehover {
static RuntimeConfig cfg;
namespace {
bool confinePointer(PHLWINDOW w){return w && w->confined;}
bool noFocus(PHLWINDOW){return false;}
bool noFollowMouse(PHLWINDOW){return false;}
bool forcedFocusActive(){return false;}
bool focusedWindowConfinesPointer(){return false;}
static PHLLS upperLayerHit,lowerLayerHit;
PHLLS stockUpperLayerHit(const Vector2D&,PHLMONITOR){return upperLayerHit;}
PHLLS stockLowerLayerHit(const Vector2D&,PHLMONITOR){return lowerLayerHit;}
static std::function<PHLWINDOW(const Vector2D&)> stockHit;
PHLWINDOW stockWindowHit(const Vector2D& p){return stockHit?stockHit(p):nullptr;}
bool shouldFocusKeyboard(const RuntimeConfig& c,PHLWINDOW w){return c.keyboardFocus!=0 && Desktop::focusState()->window()!=w;}
}
EdgeHover::EdgeHover(HANDLE h):m_handle(h){}
RuntimeConfig EdgeHover::readConfig() const{return cfg;}
