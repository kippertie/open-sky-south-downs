#pragma once
// Display-referred response shared between the offline film and the live 3D LUT.
// The live camera bakes this part once, leaving the spatial term to the film.
namespace graphics {
struct FilmResponse {
    struct Response {
        double r,g,b,sat;
        double delta;
    };
    static Response measure(double v,int treatment){
        double x=v/255.,q=1.-x;
        const bool soft=treatment==2;
        double slope=soft?.24:.395;
        double tint=x*q;
        // Anchor the blacks in the panel, bend the bright end of the
        // wing gently and protect colour in the first two shadow stops.
        double y=x+slope*tint*(x-.493)+.016*q*q*q*q-.022*x*x*x*x*x*x;
        double split=.009*(.36-x)+.021*tint*(.54-x);
        double sat=(soft?.961:.976)+.107*tint-.029*x*x;
        return {255.*(y-.76*split+.006*tint),255.*(y+.29*split),
                255.*(y+1.64*split-.008*tint),sat,soft?.082:.164};
    }
};
}
