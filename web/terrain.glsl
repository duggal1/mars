#version 300 es
precision highp float;
uniform vec2 size;
uniform float density;
out vec4 pixel;

float hash(vec2 p){
  vec3 q=fract(p.xyx*vec3(.1031,.1030,.0973));
  q+=dot(q,q.yzx+33.33);
  return fract((q.x+q.y)*q.z);
}
float noise(vec2 p){
  vec2 i=floor(p), f=fract(p);
  f=f*f*(3.-2.*f);
  return mix(mix(hash(i),hash(i+vec2(1,0)),f.x),mix(hash(i+vec2(0,1)),hash(i+1.),f.x),f.y);
}
float fbm(vec2 p){
  float sum=0.,a=.5;
  for(int j=0;j<7;j++){
    sum+=a*noise(p);
    p=mat2(1.72,1.13,-1.13,1.72)*p+17.08;
    a*=.5;
  }
  return sum;
}
float bell(float x){return exp(-x*x);}
float stars(vec2 p,float seed){
  vec2 cell=floor(p);
  float n=hash(cell+seed);
  vec2 offset=vec2(hash(cell+7.11),hash(cell+13.11))*.74+.13;
  vec2 delta=abs(fract(p)-offset);
  float core=1.-smoothstep(.023,.053,max(delta.x,delta.y));
  float cross=step(.972,n)*(1.-smoothstep(.008,.024,min(delta.x,delta.y)))*bell(length(delta)*10.);
  return (core+.63*cross+.18*bell(length(delta)*8.))*pow(n,7.);
}
void main(){
  vec2 uv=gl_FragCoord.xy/size;
  float aspect=size.x/size.y;
  float portrait=1.-smoothstep(.68,1.28,aspect);
  vec2 px=gl_FragCoord.xy/density;
  vec2 stepSize=vec2(mix(2.2,1.5,portrait))*density;
  vec2 grid=(floor(gl_FragCoord.xy/stepSize)+.5)*stepSize/size;
  float x=grid.x,y=grid.y;
  float u=(x-.5)*mix(1.,.66,portrait)+.5;
  vec2 p=vec2(aspect,1.)*uv;
  vec2 sky=vec2(aspect,1.)*grid;
  vec2 moon=vec2(mix(.195,.156,portrait)*aspect,mix(.403,.323,portrait));
  float radius=mix(.108,.057,portrait);
  float d=length(sky-moon)/radius;
  float light=bell((x-.19)*3.4);
  float haze=fbm(p*vec2(2.,4.)+31.);
  float dust=fbm(p*vec2(6.,8.)+haze*3.);
  float band=bell((uv.y-.3-.25*uv.x+.065*haze)*7.);
  float edge=smoothstep(.07,.4,abs(uv.x-.5));
  float nebula=band*(.3+edge)*smoothstep(.21,.76,haze+.5*dust-.21);
  vec3 col=mix(vec3(.014,.016,.031),vec3(.065,.082,.145),1.-smoothstep(.25,.92,uv.y));
  col+=vec3(.103,.102,.166)*nebula;
  col+=vec3(.138,.082,.11)*bell((uv.y-.29)*8.);
  float glow=bell((uv.y-.24+.05*(haze-.5))*10.);
  col+=vec3(.65,.226,.094)*glow*(.18+.82*light);
  col+=vec3(.49,.204,.083)*exp(-max(d-1.,0.)*2.6);
  float st=stars(px/21.,13.)+.66*stars(px/11.,22.)+.55*stars(px/7.,59.);
  col+=vec3(.79,.84,.99)*st*(.3+.65*edge)*smoothstep(.24,.5,y);
  if(d<1.){
    vec2 xy=(sky-moon)/radius;
    vec3 normal=vec3(xy,sqrt(max(0.,1.-d*d)));
    float sun=max(0.,dot(normal,normalize(vec3(-.92,-.4,-.52))));
    float surface=.34+.91*fbm(normal.xy*6.+normal.z*2.);
    col=vec3(.039,.035,.063)+vec3(.1,.04,.031)*surface*(1.-normal.z);
    col+=vec3(1.22,.468,.194)*pow(sun,.68)*surface;
    col+=vec3(.91,.44,.2)*pow(d,22.)*(.14+sun);
  }
  float art=d<1.?1.:0.;
  if(y<.392){
    vec2 q=vec2(u,y);
    for(int i=0;i<6;i++){
      float z=float(i)/5.;
      float drift=float(i)*15.37;
      float crest=fbm(vec2(u*(5.+2.*z),drift+4.8));
      float ridge=.244-.236*z+.022*sin(11.*u+drift)+(.116-.064*z)*(crest-.47);
      ridge+=.061*bell((u-.88)*6.)*(1.-z)+.035*bell((u-.03)*5.);
      if(i==2)ridge+=.07*smoothstep(.38,.54,crest)*bell((u-.82)*10.);
      if(i==4)ridge+=.057*sin(u*5.+1.1);
      if(i==5)ridge+=.115*smoothstep(.27,1.,u)+.028*cos(6.*u);
      float depth=ridge-y;
      if(depth<0.)continue;
      vec2 land=(q+drift)*vec2(25.,13.);
      float terrain=fbm(land+vec2(depth*(25.-38.*u),crest));
      float grain=fbm(vec2(land.x*3.,land.y*12.+8.*terrain));
      float folds=fbm(vec2(land.x*3.+4.*terrain,depth*28.+drift));
      float detail=terrain*.36+grain*.29+folds*.35;
      float rim=exp(-depth*105.)*(.4+detail);
      float facing=smoothstep(.27,.67,detail);
      vec3 distant=mix(vec3(.235,.212,.307),vec3(.752,.317,.187),light);
      vec3 stone=mix(distant,vec3(.02,.019,.044),pow(z,.76));
      stone*=.42+.74*facing;
      stone+=mix(vec3(.16,.162,.265),vec3(.63,.213,.086),light)*rim*(.23+.57*facing);
      stone+=vec3(.45,.134,.048)*light*bell((depth-.075)*23.)*(1.-z)*.72;
      col=stone;
      art=1.+z;
    }
  }
  pixel=vec4(col,art*.5);
}
