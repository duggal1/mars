#version 300 es
precision highp float;
precision highp int;
uniform vec2 size;
uniform float density;
uniform float time;
uniform vec2 pointer;
out vec4 pixel;

// Packed 5 by 7 bitmap columns: . : - + / x * = # % @
const uint font[11]=uint[](
  0x00006000u,0x00003600u,0x08100810u,0x08103e10u,0x40080808u,
  0x22140814u,0x142a1c2au,0x14281428u,0x147e147eu,0x63080462u,0x3e415d55u
);
const uint tail[11]=uint[](0u,0u,8u,8u,2u,34u,20u,20u,20u,99u,30u);
float glyph(int ch,ivec2 p){
  if(p.x>=5||p.y>=7)return 0.;
  uint column=p.x==4?tail[ch]:((font[ch]>>uint(24-8*p.x))&127u);
  return float((column>>uint(6-p.y))&1u);
}
float hash(vec3 p){
  p=fract(p*vec3(.1031,.1030,.0973));
  p+=dot(p,p.yxz+33.33);
  return fract((p.x+p.y)*p.z);
}
float noise(vec3 p){
  vec3 i=floor(p),f=fract(p);
  f=f*f*(3.-2.*f);
  vec2 e=vec2(0,1);
  return mix(
    mix(mix(hash(i),hash(i+e.yxx),f.x),mix(hash(i+e.xyx),hash(i+e.yyx),f.x),f.y),
    mix(mix(hash(i+e.xxy),hash(i+e.yxy),f.x),mix(hash(i+e.xyy),hash(i+e.yyy),f.x),f.y),f.z);
}
float fbm(vec3 p){
  float sum=0.,a=.5;
  for(int j=0;j<5;j++){sum+=a*noise(p);p=p*2.03+11.7;a*=.5;}
  return sum;
}
void main(){
  vec2 cell=vec2(7.,9.)*density*(size.x/density<650.?.86:1.16);
  vec2 grid=gl_FragCoord.xy/cell,id=floor(grid);
  float aspect=size.x/size.y;
  float radius=max(.98,aspect*.56);
  vec2 centre=vec2(aspect*.5,.7-radius);
  vec2 at=((id+.5)*cell/size*vec2(aspect,1.)-centre)/radius;
  vec2 fine=(gl_FragCoord.xy/size*vec2(aspect,1.)-centre)/radius;
  float d=length(at),smoothD=length(fine);
  vec3 sun=normalize(vec3(-.5+.5*pointer.x,.74,.3));
  vec3 col=vec3(.0196,.0196,.0235);
  // Dust in the thin air above the limb, brightest towards the sun.
  float side=.35+.65*smoothstep(-.9,.5,dot(normalize(fine+.0001),sun.xy));
  col+=vec3(.74,.25,.1)*exp(-max(smoothD-1.,0.)*13.)*side*.62;
  col+=vec3(1.,.55,.32)*exp(-abs(smoothD-1.)*130.)*side*.5;
  if(d<1.){
    vec3 n=vec3(at,sqrt(1.-d*d));
    float turn=time*.016;
    vec3 q=vec3(cos(turn)*n.x+sin(turn)*n.z,n.y,cos(turn)*n.z-sin(turn)*n.x);
    float plains=fbm(q*vec3(3.1,5.2,3.1)+3.);
    float rock=fbm(q*9.+plains*2.6);
    float seas=smoothstep(.47,.6,fbm(q*vec3(2.1,3.6,2.1)+19.));
    float light=max(0.,dot(n,sun));
    float tone=(.28+.95*rock)*(1.-.62*seas)*(.12+1.05*pow(light,.8));
    tone+=.24*pow(1.-n.z,5.)*side;
    float seed=hash(vec3(id,1.));
    int ch=int(clamp(tone*1.2+(seed-.5)*.2,0.,.999)*11.);
    vec3 crust=mix(vec3(.83,.27,.11),vec3(1.,.56,.34),smoothstep(.42,.75,rock+.16*light));
    float ink=glyph(ch,ivec2(fract(grid)*vec2(7.,9.)));
    float fade=smoothstep(.04,.52,gl_FragCoord.y/size.y);
    col=crust*(.05+.22*tone);
    col=mix(col,crust*(.3+.75*min(tone,.93)),ink*(.3+.7*min(tone,1.)));
    col=mix(vec3(.0196,.0196,.0235),col,fade);
  }
  pixel=vec4(col,1.);
}
