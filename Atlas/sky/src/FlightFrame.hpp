#pragma once
#import <dispatch/dispatch.h>
#include "Aircraft.hpp"
#include "DayFrame.hpp"
#include "Panel.h"
#include "Session.hpp"
#include "FrameMetrics.hpp"

// The flight, birds and cloud snapshots share a thread-local weather history.
// Keep weather queries and recording state on the calling thread. Geometry
// and lighting jobs write to independent buffers and join before submission.
// The optional LCD painter snapshots the readings and can span frames.
struct FlightFrame {
    dispatch_group_t jobs=dispatch_group_create();
    soaring::DayFrame sky;
    PanelWorker panel;
    bool backgroundPanel=false;
    // Only the aircraft job writes this scratch mesh. Reuse one copy
    // across dispatch threads and between sorties. Seed the complete
    // geometry before the display link starts, including control surfaces.
    Mesh exterior;
    // Written only by the hands/glass section, whichever worker draws it.
    ArmCache hands;
    void warmExterior(Scene& scene){
        Flight f;f.setAxes();
        drawAircraft(scene.wings,f,{},false,0,{},exterior);
        scene.wings.clear();
    }

    soaring::DayFrame* prepare(Scene& scene,const Session& s,const instrument::Controls& computer,
                               bool refresh,double dt,bool metal,bool direct=false,const Flight* display=nullptr){
        const auto& visible=display?*display:s.f;
        const bool internal=scene.rig.mode==ViewMode::Pilot;
        // Retain the reference path for diagnostic overlays, which must
        // precede the airframe, and for the unobstructed pilot view.
        if((internal&&!scene.cockpit)||(!internal&&(!metal||!direct||scene.diagnostics))){
            panel.invalidate();
            scene.prepare(visible,s.air,s.look,dt,s.elevation,s.ctrl);
            return nullptr;
        }
        Flight pose=visible;
        Axis eye=scene.orient(pose,s.air,s.look,dt,s.elevation,s.ctrl);
        // A fixed station in the tub. Stay in eye-relative metres from
        // here through projection, even with head motion far from base.
        Axis anchor=pose.isGrob()?pose.forward*(grob::eyeX+pose.cgShift-eye.x)+pose.right*(grob::eyeY-eye.y)+pose.up*(grob::eyeZ+eye.z):
                pose.forward*(.78+pose.cgShift-eye.x)-pose.right*eye.y+pose.up*(.07+eye.z);
        scene.airOrigin={float(anchor.x),float(anchor.y),float(anchor.z)};
        const auto cam=scene.cam;
        double aspect=scene.rig.aspect;
        auto head=scene.rig.head;
        auto controls=s.ctrl;
        bool cutaway=scene.rig.cutaway;
        int diagnostic=scene.diagnostics;
#ifdef DOWNS_FRAME_METRICS
        auto *measure=flighttest::current.sample;
#endif
        auto queue=dispatch_get_global_queue(QOS_CLASS_USER_INTERACTIVE,0);
        scene.clearMotion();
        scene.localFlights(s.f,&visible);
#ifdef DOWNS_FRAME_METRICS
        double sections[3]={};
        auto times=sections;
#endif
        if(internal)for(int i=0;i<3;++i){
            dispatch_group_async(jobs,queue,^{
#ifdef DOWNS_FRAME_METRICS
                double started=flighttest::now();
#endif
                // Off-screen cockpit parts can still cast a shadow while the pilot pans.
                const ViewCam* cull=metal&&direct?nullptr:&cam;
                drawCockpitSection(scene.cabin[i],pose,controls,head,cutaway,cam.sun,cull,aspect,i,
                                   i==2?&hands:nullptr,i==2&&metal&&direct&&scene.indexedHands?&scene.hands:nullptr);
                if(i==2&&pose.motor.rpm>0.)cockpitRotor(scene.cabin[2],pose,eye,cam.sun);
#ifdef DOWNS_FRAME_METRICS
                if(measure)times[i]=flighttest::msSince(started);
#endif
            });
        }
        dispatch_group_async(jobs,queue,^{
#ifdef DOWNS_FRAME_METRICS
            double started=flighttest::now();
#endif
            drawAircraft(scene.wings,pose,eye,internal,diagnostic,cam.sun,exterior,
                         !internal&&scene.indexedHands?&scene.hands:nullptr,scene.portrait(),metal&&direct&&scene.clearCoat);
#ifdef DOWNS_FRAME_METRICS
            if(measure)measure->wings=flighttest::msSince(started);
#endif
        });
        scene.life.update(scene.moving,scene.land,s.air,s.f,dt,&scene);
        bool lit=metal && scene.atmosphere.datedSky();
        if(lit){
            sky.active=true;
#ifdef DOWNS_FRAME_METRICS
            double weatherStart=flighttest::now();
#endif
            sky.gather(scene);
#ifdef DOWNS_FRAME_METRICS
            if(measure)measure->weather=flighttest::msSince(weatherStart);
#endif
            int edge=soaring::DayFrame::edge;
            dispatch_group_async(jobs,queue,^{
#ifdef DOWNS_FRAME_METRICS
                double started=flighttest::now();
#endif
                sky.light(cam,edge);
#ifdef DOWNS_FRAME_METRICS
                if(measure)measure->shadow=flighttest::msSince(started);
#endif
            });
        }
        // During an LCD redraw overlap terrain selection and traffic with
        // AppKit. The two use separate output buffers and immutable land.
        // Other frames leave the main thread available to do that work.
#ifdef DOWNS_FRAME_METRICS
        auto ticket=flighttest::current;
#endif
        auto surroundings=^{
#ifdef DOWNS_FRAME_METRICS
            auto prior=flighttest::current;
            flighttest::current=ticket;
            double started=flighttest::now();
#endif
            scene.surroundings(s.f);
#ifdef DOWNS_FRAME_METRICS
            if(measure)measure->scenery=flighttest::msSince(started);
            flighttest::current=prior;
#endif
        };
        if(internal&&refresh)dispatch_group_async(jobs,queue,surroundings);
        else surroundings();
#ifdef DOWNS_FRAME_METRICS
        double begin=flighttest::now();
#endif
        if(!internal){
            panel.invalidate();
        }else if(backgroundPanel&&metal&&!s.paused&&scene.dials.revision){
            panel.step(scene.dials,s,scene.land,computer,refresh,&scene.contacts);
        }else{
            panel.invalidate();
            if(refresh)updateDials(scene.dials,s.f,&scene.land,&s,&computer,&scene.contacts);
        }
#ifdef DOWNS_FRAME_METRICS
        if(measure){measure->widgets=internal&&refresh;measure->panel=flighttest::msSince(begin);}
        begin=flighttest::now();
#endif
        dispatch_group_wait(jobs,DISPATCH_TIME_FOREVER);
#ifdef DOWNS_FRAME_METRICS
        if(measure){measure->join=flighttest::msSince(begin);measure->cockpit=std::max({times[0],times[1],times[2]});}
        begin=flighttest::now();
#endif
        // Keep the external view's optical wisps out of the lighting job.
        // Only the owner may touch the thread-local weather history.
        if(lit&&!internal){
            if(scene.hideWater)sky.cells.clear();
            else soaring::convectiveSigns(scene.land,scene.atmosphere,scene.airTime,cam.eye.x,cam.eye.y,sky.cells);
        }
        // Same triangle order as Scene::prepare, including the glazing last.
        if(!metal||!direct){
            auto& dst=scene.moving;
            size_t needed=scene.motionCount();
            if(needed>dst.capacity())dst.reserve(needed+8192);
            scene.aircraftParts([&](const Mesh& part){dst.insert(dst.end(),part.begin(),part.end());});
            scene.wings.clear();for(auto& part:scene.cabin)part.clear();
        }
#ifdef DOWNS_FRAME_METRICS
        if(measure)measure->assemble=flighttest::msSince(begin);
#endif
        return lit?&sky:nullptr;
    }
};
