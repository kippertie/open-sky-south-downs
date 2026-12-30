#pragma once
#import <Cocoa/Cocoa.h>
#include "Session.hpp"
#include "WeatherLab.hpp"
enum UIAction {
    uiNone=0, uiPlay,uiRoute,uiWind,uiAssist,uiStick,uiRestart,uiSound,uiCamera,
    uiHead,uiField,uiHeight,uiFore,uiAnalyse,uiBallast,uiCG,uiReplay,uiRecord,
    uiTakeOver,uiSpeed,uiSave,uiSeek,uiHelp,uiScreen,uiResetView,uiBack,uiNext,uiStats,uiTrials,uiSlow,uiBreak,uiRudder,uiLoop,uiConfig,uiDive,uiScale,uiWatch,uiPanel,uiPilot,uiCutaway,uiBlock,
    uiWeather,uiFair,uiBlue,uiSingle,uiShear,uiRidge,uiSeed,uiFlyFair,uiFlySingle,uiThermal,uiOpenLab,uiGuide,uiNextCore,uiSurvey,uiSources,uiGround,uiHoldStand,uiVarioGain,uiVarioSwitch,uiSetup,uiColour,uiGrass,uiShortCrop,uiPloughed,uiGlory,uiSunset,uiPilotPage,uiLandPage,uiGear,uiStepBrake,
    uiChoices,uiPlanner,uiTow,uiShower,uiRidgeGuide,uiScenery,uiFlightTests,uiApproaches,uiLashamLocal,uiLashamDowns,
    uiElectric,uiFCU,uiCooling,uiGuard,uiPower,uiEncoder,uiThrottle,uiPush,uiTraffic,uiTugCamera,uiDetail,uiCloudBase,
    uiHangar=120,uiGrobStart,uiGrobParked,uiGrobCruise,uiGrobSail,uiSailplane,
    uiMotor,uiStarter,uiMagneto,uiPitch,uiFine,uiCoarse,uiFeather,uiHeat,uiParking,
    uiIdle,uiLess,uiMore,uiFull,uiGrobSlider,
    uiRouteFirst=200,uiAirFirst=250,uiDayFirst=300
};
NSString* airLabel(int index);
@interface Overlay : NSView
@property(nonatomic,copy) NSString* taskLabel;
- (void)update:(Session*)p scene:(Scene*)scene metal:(BOOL)hardware;
- (int)action:(NSPoint)pt;
- (NSPoint)encoder;
- (double)fraction:(NSPoint)pt;
- (void)trial:(int)idNumber;
- (int)trialNumber;
- (void)observer:(weatherlab::Observer*)lab;
- (BOOL)guideEnabled;
- (void)resetGuide;
- (void)toggleGuide;
- (void)nextCore;
- (void)toast:(NSString*)message;
@end
