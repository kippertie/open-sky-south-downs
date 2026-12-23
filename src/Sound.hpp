#pragma once
#include "Core.hpp"
#include "AirContacts.hpp"
#include <memory>

// Single owner. Call these methods from the app thread.
class Sound {
    struct Impl;
    std::unique_ptr<Impl> p;
public:
    Sound();
    ~Sound();
    void start();
    void update(const Flight&, const Controls&, bool muted, bool varioEnabled, float varioGain=.7f,
                const Weather* weather=nullptr,const instrument::Contacts* contacts=nullptr,float robinCamera=0.f);
    void stop();
};
