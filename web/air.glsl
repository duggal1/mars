#version 300 es
precision highp float;
precision highp int;
uniform vec2 size;
uniform float density;
uniform float time;
uniform sampler2D landscape;
out vec4 pixel;

// Packed 5 by 7 bitmap columns: . : - + / x * = # % @
const uint font[11]=uint[](
  0x00006000u,0x00003600u,0x08100810u,0x08103e10u,0x40080808u,
  0x22140814u,0x142a1c2au,0x14281428u,0x147e147eu,0x63080462u,0x3e415d55u
);
float glyph(int ch,ivec2 p){
  if(p.x>=5||p.y>=7)return 0.;
  uint bits=font[ch];
  uint column=p.x==4?uint(ch==10?30:ch==9?99:ch==8?20:ch==7?20:ch==6?20:ch==5?34:ch==4?2:ch==3?8:ch==2?8:0):((bits>>uint(24-8*p.x))&127u);
  return float((column>>uint(6-p.y))&1u);
}
float hash(vec2 p){return fract(52.982*fract(dot(p,vec2(.06711,.0058388))));}
void main(){
  vec2 uv=gl_FragCoord.xy/size;
  vec4 base=texture(landscape,uv);
  vec3 rgb=base.rgb;
  float scale=density*(size.x/density<650.?1.:1.24);
  vec2 grid=gl_FragCoord.xy/(vec2(7.,9.)*scale);
  vec2 id=floor(grid);
  float seed=hash(id);
  vec4 cell=texture(landscape,(id+.5)*vec2(7.,9.)*scale/size);
  float l=dot(cell.rgb,vec3(.37,.45,.18));
  float wind=sin(7.*uv.x-.24*time)+.48*sin(13.*uv.x-.15*time);
  float veil=exp(-pow(abs(uv.y-.183-.017*wind)*26.,2.));
  float gust=sin(8.*uv.x-.32*time+4.*sin(uv.y*37.+.12*time));
  rgb+=vec3(.068,.032,.03)*veil*(.64+.36*gust);
  if(cell.a>.35){
    float value=clamp(pow(l,.69)*1.54+(seed-.5)*.37,0.,1.);
    int ch=int(value*10.);
    float ink=glyph(ch,ivec2(fract(grid)*vec2(7.,9.)));
    vec3 tint=cell.r>cell.b?vec3(1.,.53,.28):vec3(.56,.61,.87);
    float strength=smoothstep(.017,.17,l);
    rgb=mix(rgb,cell.rgb,.33)*(.64+.08*seed)+tint*ink*(.07+.44*strength);
  }else{
    rgb+=vec3(.014,.011,.016)*(hash(gl_FragCoord.xy)-.5);
    rgb*=1.+smoothstep(.25,.77,l)*sin(time*1.4+seed*29.)*.25;
  }
  pixel=vec4(rgb,1.);
}
