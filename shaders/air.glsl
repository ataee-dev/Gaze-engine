// Exponential optical depths in kilometres. Horizon curvature limits the air mass.
vec3 airTransmittance(float elevation){
    float mu=max(elevation,0.);
    float ray=8./sqrt(mu*mu+.0025);
    float aerosol=1.2/sqrt(mu*mu+.00065);
    return exp(-vec3(.0058,.0135,.0331)*ray-.006*aerosol);
}
vec3 skyScatter(vec3 d,vec3 sunDir){
    float mu=clamp(dot(d,sunDir),-1.,1.);
    float g=.76;
    float rayPhase=.0596831*(1.+mu*mu);
    float miePhase=.0795775*(1.-g*g)/pow(1.+g*g-2.*g*mu,1.5);
    vec3 tr=airTransmittance(d.y);
    vec3 phase=mix(vec3(rayPhase),vec3(miePhase),vec3(.134,.062,.026));
    vec3 solarTr=airTransmittance(sunDir.y+.025);
    return 17.*(1.-tr)*phase*solarTr+vec3(.024,.043,.082)*(1.-tr);
}
