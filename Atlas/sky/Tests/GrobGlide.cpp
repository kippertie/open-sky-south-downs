#include "GrobEngine.hpp"
#include "NavComputer.hpp"
#include <cassert>
#include <cstdio>

using namespace instrument;

namespace {
constexpr double leg = 10000.;

bool near(double a,double b,double tolerance) {
    return std::abs(a-b)<=tolerance;
}

grob::State reference() {
    grob::State tourer;
    tourer.equipped=true;
    tourer.load.crew=178.;
    tourer.load.litres=58.;
    assert(near(tourer.load.mass(),850.,.001)&&tourer.load.valid());
    return tourer;
}

Glide plan(const grob::State& tourer,double along=0.,double cross=0.,double height=0.,
           double mc=0.,double wet=0.) {
    return glide(leg,along,cross,0.,height,mc,wet,&tourer);
}

void polarAndWeather() {
    const auto tourer=reference();
    const auto dry=plan(tourer);
    assert(dry.valid&&near(dry.eas*3.6,115.,.15));
    assert(near(leg/dry.loss,28.,.10));
    assert(near(grobPolar::drySink(grobPolar::minimumSinkEas),1.10,.002));
    assert(near(grobPolar::drySink(176./3.6),2.697,.015));
    assert(near(grobPolar::drySink(205./3.6),4.122,.02));

    const auto rain=plan(tourer,0.,0.,0.,0.,1.);
    assert(rain.valid&&rain.loss>1.10*dry.loss);
    assert(rain.eas*3.6>=1.20*(74.+10.));
    assert(rain.eas<dry.eas);

    const auto head=plan(tourer,-10.),tail=plan(tourer,10.);
    assert(head.valid&&head.eas>dry.eas&&head.loss>dry.loss&&head.seconds>dry.seconds);
    assert(tail.valid&&tail.eas<dry.eas&&tail.loss<dry.loss&&tail.seconds<dry.seconds);
    const auto cross=plan(tourer,0.,10.),otherSide=plan(tourer,0.,-10.);
    assert(cross.valid&&cross.eas>dry.eas&&cross.loss>dry.loss);
    assert(cross.eas==otherSide.eas&&cross.loss==otherSide.loss&&cross.seconds==otherSide.seconds);
    assert(!plan(tourer,0.,70.).valid&&!plan(tourer,-70.).valid);

    const auto fast=plan(tourer,0.,0.,0.,1.5);
    assert(fast.valid&&fast.eas>dry.eas&&fast.seconds<dry.seconds&&fast.loss>dry.loss);
    const auto up=plan(tourer,0.,0.,3000.);
    assert(up.valid&&near(up.eas,dry.eas,.003)&&near(up.loss,dry.loss,.02));
    assert(near(up.seconds,dry.seconds*std::sqrt(ship::sigma(3000.)),.05));

    const auto upper=plan(tourer,-50.,10.,4000.,10.);
    assert(upper.valid&&near(upper.eas*3.6,211.,.01));
    assert(upper.eas<grob::speedLimit(4000.));
    assert(!glide(-50.,0.,0.,0.,0.,0.,0.,&tourer).valid);
    assert(glide(0.,0.,0.,0.,0.,0.,0.,&tourer).valid);
    std::printf("850 kg still-air glide %.1f km/h IAS, %.1f:1 dry, %.1f:1 wet\n",
                dry.eas*3.6,leg/dry.loss,leg/rain.loss);
}

void aircraftAndLoading() {
    auto tourer=reference();
    const auto full=plan(tourer);
    tourer.load.litres-=40.;
    const auto lowFuel=plan(tourer);
    assert(lowFuel.valid&&lowFuel.eas<full.eas);
    assert(near(lowFuel.eas,full.eas*std::sqrt(tourer.load.mass()/850.),.003));
    tourer.load.crew=85.;
    const auto solo=plan(tourer);
    assert(solo.valid&&solo.eas<lowFuel.eas&&near(solo.loss,full.loss,.025));

    grob::Demand demand;
    grob::engineInit(tourer,demand,grob::Start::Cruise);
    assert(tourer.engine.firing&&tourer.engine.watts>1000.);
    const auto powered=plan(tourer);
    assert(powered.eas==solo.eas&&powered.loss==solo.loss&&powered.seconds==solo.seconds);

    Controls c;
    c.page=Page::Cruise;
    c.mc=0.;
    const auto& site=c.site();
    const std::vector<Fix> fixes{{40.,site.x-leg,site.y,34.,3.4}};
    constexpr double altitude=900.,target=138.;
    const auto navigation=read(fixes,altitude,0.,target,c,.6,&tourer);
    const auto expected=plan(tourer,0.,0.,altitude,0.,.6);
    assert(navigation.touring&&navigation.leg.valid);
    assert(navigation.leg.eas==expected.eas&&navigation.leg.loss==expected.loss);
    assert(near(navigation.arrival,altitude-target-reserve-expected.loss,.001));
    const auto legacy=read(fixes,altitude,0.,target,c,.6);
    assert(!legacy.touring&&legacy.leg.valid&&legacy.leg.loss<navigation.leg.loss);
    assert(legacy.leg.eas==glide(leg,0.,0.,0.,altitude,0.,.6).eas);
    const auto baseline=glide(leg,0.,0.,0.,0.,0.);
    assert(near(baseline.eas*3.6,90.4966,.002)&&near(baseline.loss,207.84,.02));
}
}

int main() {
    polarAndWeather();
    aircraftAndLoading();
    std::puts("Touring glide polar, speed to fly and navigation margins passed.");
}
