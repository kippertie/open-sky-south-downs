#pragma once
#import <Cocoa/Cocoa.h>
#include "Scene.hpp"
namespace instrument {struct Controls;}
void updateDials(Image&,const Flight&,const Land* =nullptr,const Session* history=nullptr,const instrument::Controls* computer=nullptr,const instrument::Contacts* nearby=nullptr);

#include <memory>
// One pending bitmap. Only the main thread touches the session and consumes
// completed work. The land grid is immutable and outlives this worker.
class PanelWorker {
    struct State;
    std::unique_ptr<State> state;
public:
    PanelWorker();
    ~PanelWorker();
    void invalidate();
    void step(Image&,const Session&,const Land&,const instrument::Controls&,bool refresh,const instrument::Contacts* nearby=nullptr);
};
