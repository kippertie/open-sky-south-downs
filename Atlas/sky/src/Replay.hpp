#pragma once
#include "Soaring.hpp"
#include "PilotHead.hpp"
#include "TurnWind.hpp"
#include <fstream>
#include <iomanip>
#include <locale>

// The sample at tick i stores the state AFTER applying its controls. To
// simulate forward from i, feed i+1's controls and weather into the solver.
// Keeping the complete Flight also preserves flow memory, rates, filters,
// actuator positions and flex, even when the oldest frame wraps mid-flight.
struct ReplayFrame {
    Flight f;
    Controls ctrl;
    Weather air;
    PilotHead head;
    double x,y,quiet,ground;
    int assist;
    bool spring,outside;
    int brakeSteps=0;
};

class ReplayTape {
    std::vector<ReplayFrame> frames;
    // A moving 4 Hz sampling grid can request any of the 120 tick phases.
    // Mirror just the five values it needs in physical tape order, so an
    // LCD update need not touch hundreds of old full-state pages.
    std::vector<instrument::Fix> fixes;
    size_t first=0, count=0;
public:
    static constexpr const char* touringRegistration="G-CHIG";
    // Keep one small fix per second beyond the two-minute replay. Only
    // commit ticks that actually leave the circular buffer, so taking
    // over a replay can never leave a future point in the saved flight.
    struct RecordedFix {
        double x,y,z,time,epoch;
        int ordinal;
        float motorWatts;
        bool towing,touring,pistonFiring;
    };
    struct History {
        std::vector<RecordedFix> rows;
        size_t ticks=0;
        float peak=0;
        bool pistonFiring=false;
        void consume(const ReplayFrame& r){
            const auto& f=r.f;
            peak=std::max(peak,float(f.powerWatts()));
            const bool touring=f.isGrob();
            pistonFiring|=touring&&f.tourer.engine.firing;
            if(!(ticks++%hz)){
                rows.push_back({f.x,f.y,f.z,f.time,r.air.epoch,r.air.ordinal,peak,f.tow.engaged(),touring,pistonFiring});
                peak=0;
                pistonFiring=false;
            }
        }
    };
private:
    History history;

    static void touringHeader(std::ostream& out){
        out<<",grob_registration,grob_origin,grob_crew_kg,grob_fuel_usable_L,grob_fuel_total_L,grob_mass_kg,grob_cg_aft_m"
             ",grob_throttle_command,grob_pitch_command,grob_ignition_command,grob_starter_serial,grob_carb_heat_command,grob_parking_command"
             ",grob_port_brake_command,grob_starboard_brake_command"
             ",grob_throttle,grob_pitch,grob_ignition,grob_starter_processed,grob_carb_heat,grob_rpm,grob_prop_azimuth_rad,grob_prop_coarse,grob_prop_feather"
             ",grob_shaft_W,grob_thrust_N,grob_prop_torque_Nm,grob_prop_advance,grob_slipstream_mps,grob_start_remaining_s,grob_fuel_Lph"
             ",grob_oil_C,grob_head_C,grob_oil_bar,grob_amps,grob_volts,grob_running_s,grob_charge,grob_roughness,grob_over_limit_s,grob_firing,grob_cranking"
             ",grob_trim_tab_rad,grob_incidence_rad,grob_density_alt_m,grob_prop_clearance_m,grob_wing_clearance_m,grob_tip_clearance_m,grob_air_distance_m"
             ",grob_parked,grob_on_ground,grob_departed,grob_brake_hold,grob_ground_s,grob_air_s,grob_main_air_s,grob_tail_steer_rad,grob_port_toe,grob_starboard_toe";
        for(auto wheel:{"port","starboard","tail"})
            for(auto quantity:{"compression_m","spin_rad_s","angle_rad","load_N"})
                out<<",grob_"<<wheel<<'_'<<quantity;
    }

    static void touringRow(std::ostream& out,const grob::State& t,const grob::Demand& d){
        const auto& e=t.engine;
        const auto& gear=t.gear;
        out<<','<<touringRegistration<<','<<int(t.origin)<<','<<t.load.crew<<','<<t.load.litres
           <<','<<t.load.fuelMass()/grob::fuelDensity<<','<<t.load.mass()<<','<<t.load.arm()
           <<','<<d.throttle<<','<<int(d.pitch)<<','<<d.ignition<<','<<d.crank<<','<<d.heat<<','<<d.parking
           <<','<<d.portBrake<<','<<d.starboardBrake
           <<','<<e.throttle<<','<<int(e.selected)<<','<<e.ignition<<','<<e.cranked<<','<<e.heat<<','<<e.rpm
           <<','<<e.azimuth<<','<<e.coarse<<','<<e.feather
           <<','<<e.watts<<','<<e.thrust<<','<<e.torque<<','<<e.advance<<','<<e.slipstream<<','<<e.startTime<<','<<e.litresHour
           <<','<<e.oil<<','<<e.head<<','<<e.oilBar<<','<<e.amps<<','<<e.volts<<','<<e.runTime<<','<<e.charge<<','<<e.rough
           <<','<<e.over<<','<<e.firing<<','<<e.cranking
           <<','<<t.tab<<','<<t.incidence<<','<<t.densityAlt<<','<<t.propClearance<<','<<t.wingClearance
           <<','<<t.tipClearance<<','<<t.airDistance
           <<','<<gear.parked<<','<<gear.ground<<','<<gear.departed<<','<<gear.brakeHold<<','<<gear.groundTime
           <<','<<gear.airTime<<','<<gear.mainAir<<','<<gear.steer<<','<<gear.toe[0]<<','<<gear.toe[1];
        for(int i=0;i<3;++i)
            out<<','<<gear.compression[i]<<','<<gear.spin[i]<<','<<gear.angle[i]<<','<<gear.load[i];
    }
public:
    std::vector<RecordedFix> recordedFlight() const {
        History full=history;
        for(size_t i=0;i<count;i++)full.consume((*this)[i]);
        // A partial second at shutdown has no second timestamp of
        // its own. Keep even a short power pulse in the final fix.
        if(!full.rows.empty()){
            auto& last=full.rows.back();
            last.motorWatts=std::max(last.motorWatts,full.peak);
            last.pistonFiring|=full.pistonFiring;
        }
        return std::move(full.rows);
    }
    static constexpr int hz=120;
    static constexpr size_t capacity=120*hz+1; // both endpoints of 120 seconds
    static constexpr double step=1./hz;
    size_t size() const {return count;}
    double recordedDuration()const{
        if(!count)return 0.;
        return (history.ticks+count-1)*step;
    }
    void clear(){first=count=0;history.rows.clear();history.peak=0;history.ticks=0;history.pistonFiring=false;}
    const ReplayFrame& operator[](size_t i) const {return frames[(first+i)%capacity];}

    instrument::Fix fix(size_t i) const {return fixes[(first+i)%capacity];}
    void append(const ReplayFrame& frame){
        // Allocate once, fault pages in as used. No moving older samples,
        // including after a fork that straddles the end of the buffer.
        if(frames.empty()){frames.reserve(capacity);fixes.reserve(capacity);}
        if(count==capacity)history.consume(frames[first]);
        size_t slot=(first+count)%capacity;
        const auto& f=frame.f;
        instrument::Fix reading{f.time,f.x,f.y,f.tas,f.vario};
        if(slot==frames.size()){frames.push_back(frame);fixes.push_back(reading);}
        else{frames[slot]=frame;fixes[slot]=reading;}
        if(count==capacity)first=(first+1)%capacity;
        else ++count;
    }
    void truncateAfter(size_t i){count=i+1;}

    // Portable numeric trace, always oldest to newest, independent of the
    // current playback cursor. Exact inputs, higher precision for pose, and
    // shorter strip diagnostics to bound file size. No locale separators.
    bool exportCSV(const std::string& path) const {
        if(count<2)return false;
        std::ofstream out(path);
        if(!out)return false;
        out.imbue(std::locale::classic());
        const bool touring=(*this)[0].f.isGrob();
        out<<"tick,time_s,stick,pull,rudder,trim,brake,assist,flap_detent,pointer_x,pointer_y,spring,quiet_s"
             ",wind_from_rad,wind_mps,turbulence,thermal,cg_shift_m,ballast_kg"
             ",east_m,north_m,alt_m,ground_m,ve_mps,vn_mps,vu_mps"
             ",forward_e,forward_n,forward_u,right_e,right_n,right_u,up_e,up_n,up_u"
             ",hdg_rad,pitch_rad,bank_rad,roll_rad_s,pitch_rad_s,yaw_rad_s"
             ",tas_mps,ias_mps,climb_mps,vario_mps,lift_mps,g,alpha_rad,beta_rad"
             ",left_rad,right_rad,elevator_rad,rudder_rad,flap_rad,brake_actual"
             ",flex_l_m,flex_r_m,specific_x_mps2,specific_y_mps2,specific_z_mps2"
             ",mx_Nm,my_Nm,mz_Nm,cl,cd,stall,root_sep,tip_sep,sep_l,sep_r"
             ",buffet,shudder,downwash_rad,tail_alpha_rad,tail_lift_N,fin_force_N,crashed,outside";
        for(int i=0;i<2*FlowHistory::stations;++i){
            for(auto name:{"alpha_rad","lift_N","drag_N","wind_mps","sep"})
                out<<','<<(i%2?'R':'L')<<(i/2+1)<<'_'<<name;
        }
        out<<",gear_command,gear_actual,brake_detent,wing_profile_N,induced_N,control_N,separated_N,body_N,tail_N,gear_N,brakes_N,unsteady"
             ",vne_ias_mps,limit_ias_mps,g_max,g_min,root_left_Nm,root_right_Nm,load_ratio,elastic_m,flutter,damage,warning,failure,weather_day,weather_seed,weather_epoch_s,wind_east_mps,wind_north_mps,day_of_year,solar_gain,humidity_delta_kgkg,alt_ft,agl_ft,ias_kt,tas_kt,climb_kt,te_kt,air_kt,wind_kt,xc_window_s,xc_kmh,rolling,stopped,ground_loop,wing_drag,hit_side,impact,surface,roll_mps,roll_m,sink_mps,bounced"
             ",rain_mm_h,wing_wetness,air_distance_m,weather_pattern,development,temperature_offset,front_km,mixing_depth,tow_route,tow_end,cable_N,tug_east_m,tug_north_m,tug_msl_m,fcu,guard,power_switch,dial,press,rotor,motor_W,motor_rpm,volts,amps,remaining_Wh,thrust_N,motor_degC,controller_degC,pack_degC,cloud_base_target_msl_m,shear_ms_per_1500m,front_offset_s,lapse_c_km,ascent_cm_s,land_sea_c,change_utc_h,duration_h,change_c,change_kgkg,change_c_km,change_cm_s,change_heating,sun_anchor_s";
        if(touring)touringHeader(out);
        out<<'\n';
        auto axis=[&](Axis a){out<<','<<a.x<<','<<a.y<<','<<a.z;};
        for(size_t i=0;i<count&&out;++i){
            const ReplayFrame& r=(*this)[i];
            const Flight& f=r.f;
            const Controls& c=r.ctrl;
            const auto& d=f.surfaces;
            out<<std::setprecision(17)<<i<<','<<f.time
               <<','<<c.stick<<','<<c.pull<<','<<c.rudder<<','<<c.trim<<','<<c.brake<<','<<c.assist<<','<<c.flap
               <<','<<r.x<<','<<r.y<<','<<r.spring<<','<<r.quiet
               <<','<<r.air.from<<','<<r.air.speed<<','<<r.air.turbulence<<','<<r.air.thermal<<','<<f.cgShift<<','<<f.ballast
               <<','<<f.x<<','<<f.y<<','<<f.z<<','<<r.ground<<','<<f.extra[0]<<','<<f.extra[1]<<','<<f.extra[2];
            axis(f.forward);axis(f.right);axis(f.up);
            out<<std::setprecision(9)
               <<','<<f.hdg<<','<<f.pitch<<','<<f.bank<<','<<f.rollRate<<','<<f.pitchRate<<','<<f.yawRate
               <<','<<f.tas<<','<<f.ias<<','<<f.climb<<','<<f.vario<<','<<f.airLift<<','<<f.g<<','<<f.alpha<<','<<f.beta
               <<','<<d.left<<','<<d.right<<','<<d.elevator<<','<<d.rudder<<','<<d.flap<<','<<d.brake
               <<','<<f.flexLeft<<','<<f.flexRight;
            axis(f.specific);axis(f.moments);
            out<<','<<f.clWing<<','<<f.cdWing<<','<<f.stall<<','<<f.rootSep<<','<<f.tipSep<<','<<f.sepL<<','<<f.sepR
               <<','<<f.buffet<<','<<f.shudder<<','<<f.downwash<<','<<f.tailAlpha<<','<<f.tailLift<<','<<f.finForce
               <<','<<f.crashed<<','<<r.outside<<std::setprecision(5);
            for(size_t j=0;j<f.strips.size();++j){
                const auto& s=f.strips[j];
                out<<','<<s.alpha<<','<<s.lift<<','<<s.drag<<','<<s.wind<<','<<f.flow.separation[j];
            }
            out<<std::setprecision(9)<<','<<c.gear<<','<<d.gear<<','<<r.brakeSteps
               <<','<<f.profileDrag<<','<<f.inducedDrag<<','<<f.surfaceDrag<<','<<f.detachedDrag
               <<','<<f.bodyDrag<<','<<f.tailDrag<<','<<f.gearDrag<<','<<f.brakeDrag<<','<<f.unsteady;
            const auto& a=f.structure;
            out<<','<<a.vne<<','<<a.vmax<<','<<a.gMax<<','<<a.gMin<<','<<a.root[0]<<','<<a.root[1]
               <<','<<a.load<<','<<a.mode<<','<<a.flutter<<','<<a.damage<<','<<int(a.warning)<<','<<int(a.failure)
               <<','<<r.air.day<<','<<r.air.seed<<','<<std::setprecision(17)<<r.air.epoch<<','<<f.windEast<<','<<f.windNorth<<','<<r.air.ordinal<<','<<r.air.heating<<','<<r.air.moisture;
            const auto& start=(*this)[i>60*hz?i-60*hz:0].f;
            const double period=f.time-start.time;
            out<<','<<british::feet(f.z)<<','<<british::feet(f.z-r.ground)
               <<','<<british::knots(f.ias)<<','<<british::knots(f.tas)<<','<<british::knots(f.climb)
               <<','<<british::knots(f.vario)<<','<<british::knots(f.airLift)<<','<<british::knots(r.air.speed)
               <<','<<period<<',';
            if(period>=5.)out<<british::kmh(std::hypot(f.x-start.x,f.y-start.y)/period);
            const auto& l=f.landing;
            out<<','<<l.rolling<<','<<l.stopped<<','<<l.loop<<','<<l.tip<<','<<l.hitSide
               <<','<<int(l.impact)<<','<<int(l.surface)<<','<<l.speed<<','<<l.distance
               <<','<<l.sink<<','<<l.bounced<<','<<8.*f.rain<<','<<f.wetness<<','<<f.waterTravel;
            const auto& m=f.motor;
            const auto now=fronts::at(r.air,f.time);
            const auto& trend=r.air.trend;
            out<<','<<int(now.pattern)<<','<<now.development<<','<<r.air.temperatureBias<<','<<r.air.frontKm<<','<<r.air.mixingDepth
               <<','<<int(f.tow.destination)<<','<<int(f.tow.end)<<','<<f.tow.tension
               <<','<<f.tow.tug.x<<','<<f.tow.tug.y<<','<<f.tow.tug.z
               <<','<<c.electrical.display<<','<<c.electrical.guard<<','<<c.electrical.power
               <<','<<c.electrical.clicks<<','<<c.electrical.press<<','<<int(m.mode)
               <<','<<m.watts<<','<<m.rpm<<','<<m.volts<<','<<m.amps<<','<<m.remaining<<','<<m.force
               <<','<<m.motor<<','<<m.controller<<','<<m.battery<<','<<r.air.cloudBaseMSL<<','<<r.air.shearMS<<','<<r.air.epoch
               <<','<<r.air.lapse<<','<<r.air.uplift<<','<<r.air.contrast<<','<<trend.hour<<','<<trend.hours<<','<<trend.temperature
               <<','<<trend.moisture<<','<<trend.lapse<<','<<trend.uplift<<','<<trend.heating<<','<<r.air.sunAnchor;
            if(touring)touringRow(out,f.tourer,c.piston);
            out<<'\n';
        }
        out.close();
        return bool(out);
    }
};
