layout(binding=0) uniform sampler3D vaporTex;
layout(location=19) uniform vec3 cloudSettings; // steps, density, wind
float densityAt(vec3 p,float cover){
    float h=clamp((p.y-1.1)/1.45,0.,1.);
    float shape=smoothstep(0.,.19,h)*(1.-smoothstep(.42,1.,h));
    vec3 q=p*vec3(.053,.081,.053);
    float f=textureLod(vaporTex,q,0.).x*.58+textureLod(vaporTex,q*2.15,0.).x*.26+
            textureLod(vaporTex,q*5.2,0.).x*.12+textureLod(vaporTex,q*11.4,0.).x*.04;
    return shape*smoothstep(.55-.18*cover,.83-.2*cover,f);
}
vec3 cloudLayer(vec3 sky,vec3 origin,vec3 d,vec3 sunDir,float seconds,float storm,float daylight){
    if(d.y<=.012||cloudSettings.x<1.||cloudSettings.y<=0.)return sky;
    float cover=clamp(.17+storm*.81,0.,1.);
    float stepLen=1.45/(max(.055,d.y)*cloudSettings.x);
    vec3 start=vec3(origin.x,0,origin.z)*.001+vec3(.018,0,-.007)*seconds*cloudSettings.z;
    vec3 pos=start+d*(1.1/max(.055,d.y)+.5*stepLen);
    vec3 light=airTransmittance(sunDir.y+.03);
    float edge=pow(max(0.,dot(d,sunDir)),12.);
    vec3 sum=vec3(0);
    float trans=1.;
    for(int i=0;i<int(cloudSettings.x);i++,pos+=d*stepLen){
        float rho=densityAt(pos,cover)*cloudSettings.y;
        if(rho<.002)continue;
        float optical=densityAt(pos+sunDir*.33,cover)+densityAt(pos+sunDir*.94,cover);
        float beam=exp(-3.2*optical);
        vec3 ambient=mix(vec3(.145,.195,.266),vec3(.61,.67,.76),smoothstep(1.1,2.38,pos.y));
        vec3 source=ambient*(1.-.4*storm)+light*beam*(.85+1.6*edge)*(1.-.53*storm);
        float absorb=1.-exp(-rho*stepLen*6.4);
        sum+=source*(trans*absorb);
        trans*=1.-absorb;
        if(trans<.008)break;
    }
    return mix(sky,sky*trans+sum*(.035+.965*daylight),smoothstep(.02,.16,d.y));
}
