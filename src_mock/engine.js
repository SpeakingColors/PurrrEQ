/* PurrrEQ engine. Runs in the browser for the mockup; the plugin gets the same maths.
   Filters: analog curves with their level matched at 0 Hz, at the band and at the top, so bells near 20 kHz are not squashed.
   Every band can also react to the level (dynamics) and add harmonics of its own range (saturation, with anti-aliasing). */
class PurrEngine{
 constructor(sr){this.sr=sr;this.g={out:0,scale:100,auto:0,bypass:0};this.b=[];this.post=null;this.playing=false;this.pos=0;this.srcL=this.srcR=null;this.mk=1;this.ei=this.eo=0;this.pk=[0,0,0,0];this.since=0;this.fade=0;this.solo=-1;this.byp=0;this.go=1;}
 static get MAX(){return 24;}
 static def(o){return Object.assign({type:0,f:1000,g:0,q:1,slope:12,on:1,ch:0,dyn:0,thr:-30,range:-6,ratio:3,atk:10,rel:120,sat:0,drive:0,mix:100},o);}
 /* one second order section: analog (n2 s2 + n1 s + n0) / (s2 + d1 s + d0), s in units of the band frequency */
 static sec(w0,n2,n1,n0,d1,d0){
  const r=Math.sqrt(d0),w=Math.min(w0,3.05),q=d1/(2*r),wp=w*r,e=Math.exp(-q*wp);const a1=q<=1?-2*e*Math.cos(Math.sqrt(1-q*q)*wp):-2*e*Math.cosh(Math.sqrt(q*q-1)*wp),a2=e*e;
  const mag=x=>{const re=n0-n2*x*x,im=n1*x,dr=d0-x*x,di=d1*x;return (re*re+im*im)/(dr*dr+di*di);};
  const A0=(1+a1+a2)**2,A1=(1-a1+a2)**2,A2=-4*a2,p1=Math.sin(w/2)**2,p0=1-p1,p2=4*p0*p1;const B0=A0*mag(0),B1=A1*mag(Math.PI/w),R=(A0*p0+A1*p1+A2*p2)*mag(1),B2=(R-B0*p0-B1*p1)/p2;
  const s0=Math.sqrt(Math.max(0,B0)),s1=Math.sqrt(Math.max(0,B1)),W=.5*(s0+s1),b0=.5*(W+Math.sqrt(Math.max(0,W*W+B2))),b1=.5*(s0-s1),b2=b0>1e-12?-B2/(4*b0):0;return [b0,b1,b2,a1,a2];}
 static one(w0,n1,n0){const w=Math.min(w0,3.05),a1=-Math.exp(-w),x=Math.PI/w,h0=Math.abs(n0),h1=Math.sqrt((n0*n0+n1*n1*x*x)/(1+x*x)),s0=(1+a1)*h0,s1=(1-a1)*h1;return [.5*(s0+s1),.5*(s0-s1),0,a1,0];}
 /* all sections of a band for gain g in dB */
 static sections(b,g,sr){
  const w0=2*Math.PI*b.f/sr,S=PurrEngine.sec,q=b.q,o=[],N=Math.max(1,Math.round(b.slope/6)),A=Math.pow(10,g/20),h=N>>1;
  if(b.type===0){const r=Math.sqrt(A>1?A:1/A),k=S(w0,1,r/q,1,1/(r*q),1);/* a cut is the exact mirror of a boost */o.push(A>=1?k:[1/k[0],k[3]/k[0],k[4]/k[0],k[1]/k[0],k[2]/k[0]]);}
  else if(b.type===1||b.type===2){const lo=b.type===1;if(N===1){const k=Math.sqrt(A);o.push(lo?PurrEngine.one(w0,1/k*k,A):PurrEngine.one(w0,A,1));}
   else{const z=Math.pow(A,1/(2*N)),p=1/z;for(let i=0;i<h;i++){const s=2*Math.sin(Math.PI*(2*i+1)/(4*h))/(i===0?Math.max(.2,q):1);
     /* Butterworth poles and zeros, moved apart by the gain; the middle of the slope sits on the band frequency */
     o.push(lo?S(w0,1,s*z,z*z,s*p,p*p):S(w0,z*z*z*z,s*z*z*z,z*z,s*z,z*z));}}}
  else if(b.type===3||b.type===4){const hp=b.type===3;for(let i=0;i<h;i++){let s=2*Math.sin(Math.PI*((N&1)?(i+1)/N:(2*i+1)/(2*N))/ ((N&1)?1:1));if(N&1)s=2*Math.cos(Math.PI*(i+1)/N);if(i===(N&1?h-1:0))s/=q;o.push(hp?S(w0,1,0,0,s,1):S(w0,0,0,1,s,1));}if(N&1)o.push(hp?PurrEngine.one(w0,1,0):PurrEngine.one(w0,0,1));}
  else if(b.type===5){const c=-2*Math.cos(w0),al=Math.sin(w0)/(2*q),k=1/(1+al);o.push([k,c*k,k,c*k,(1-al)*k]);}
  else if(b.type===6)o.push(S(w0,0,1/q,0,1/q,1));
  else if(b.type===7){const k=Math.sqrt(A);o.push(PurrEngine.one(w0,k,1/k));}
  return o;}
 static magDb(secs,f,sr){const w=2*Math.PI*f/sr,c=Math.cos(w),s=Math.sin(w),c2=Math.cos(2*w),s2=Math.sin(2*w);let m=1;for(const k of secs){const nr=k[0]+k[1]*c+k[2]*c2,ni=k[1]*s+k[2]*s2,dr=1+k[3]*c+k[4]*c2,di=k[3]*s+k[4]*s2;m*=(nr*nr+ni*ni)/(dr*dr+di*di);}return 10*Math.log10(m+1e-15);}
 static hasGain(t){return t<=2||t===7;} static hasDyn(t){return t<=2;} static hasSlope(t){return t>=1&&t<=4;} static hasQ(t){return t!==7;}
 msg(d){if(d.t==='src'){this.srcL=d.L;this.srcR=d.R;this.pos=0;}else if(d.t==='play')this.playing=d.on;else if(d.t==='g')Object.assign(this.g,d.g);else if(d.t==='solo')this.solo=d.i;
  else if(d.t==='bands'){d.b.forEach((n,i)=>{let s=this.b[i];if(!s||s.id!==n.id){const old=this.b.find((x,k)=>x&&x.id===n.id);s=old||{id:n.id,f:n.f,g:0,q:n.q,z:new Float64Array(64),zs:new Float64Array(8),k:null,env:0,dg:0,wet:0,sx:[0,0],si:1e-9,so:1e-9,mkS:1,key:''};}s.t=n;this.b[i]=s;d.b[i].__s=0;});this.b.length=d.b.length;}}
 /* shapes and their antiderivatives */
 static shape(k,x){return k===0?Math.tanh(x):k===1?Math.tanh(x+.45)-.4218990052500079:k===2?Math.max(-1,Math.min(1,x)):Math.sin(x);}
 static anti(k,x){const lc=v=>{const a=Math.abs(v);return a+Math.log1p(Math.exp(-2*a))-Math.LN2;};return k===0?lc(x):k===1?lc(x+.45)-.4218990052500079*x:k===2?(Math.abs(x)<=1?x*x/2:Math.abs(x)-.5):-Math.cos(x);}
 process(oL,oR,n,pL,pR){const sr=this.sr,BL=32;for(let at=0;at<n;at+=BL){const m=Math.min(BL,n-at);const x=[new Float64Array(m),new Float64Array(m)];const len=this.srcL?this.srcL.length:0,ft=this.playing&&len?1:0;
   for(let i=0;i<m;i++){this.fade+=(ft-this.fade)*.004;if(len&&this.fade>1e-4){x[0][i]=this.srcL[this.pos]*this.fade;x[1][i]=this.srcR[this.pos]*this.fade;if(++this.pos>=len)this.pos=0;}if(pL){pL[at+i]=x[0][i];pR[at+i]=x[1][i];}for(let c=0;c<2;c++){const a=Math.abs(x[c][i]);if(a>this.pk[c])this.pk[c]=a;}}
   const dry=[x[0].slice(),x[1].slice()];let ei=0,eo=0;if(this.solo>=0&&this.b[this.solo])this.listen(this.b[this.solo],x,m);else for(const s of this.b)this.band(s,x,m);
   for(let i=0;i<m;i++){ei+=dry[0][i]**2+dry[1][i]**2;eo+=x[0][i]**2+x[1][i]**2;}const a=1-Math.exp(-m/sr/.4);if(ei/m>1e-7){this.ei+=(ei/m-this.ei)*a;this.eo+=(eo/m-this.eo)*a;}const want=this.g.auto&&this.solo<0&&this.eo>1e-12?Math.max(.25,Math.min(4,Math.sqrt(this.ei/this.eo))):1;this.mk+=(want-this.mk)*(1-Math.exp(-m/sr/.15));
   const gT=Math.pow(10,this.g.out/20)*this.mk;for(let i=0;i<m;i++){this.go+=(gT-this.go)*.004;this.byp+=((this.g.bypass?1:0)-this.byp)*.006;for(let c=0;c<2;c++){let v=x[c][i]*this.go;v+=(dry[c][i]-v)*this.byp;if(!isFinite(v))v=0;(c?oR:oL)[at+i]=v;const q=Math.abs(v);if(q>this.pk[2+c])this.pk[2+c]=q;}}
   this.since+=m;if(this.since>=sr/40){this.since=0;if(this.post)this.post({t:'m',pk:this.pk.slice(),dg:this.b.map(s=>s.dg),wet:this.b.map(s=>s.wetNow||0),lv:this.b.map(s=>s.lvl===undefined?-90:s.lvl),mk:20*Math.log10(this.mk)});this.pk=[0,0,0,0];}}}
 det(s){const b=s.t,k=b.f.toFixed(2)+'/'+b.q.toFixed(3)+'/'+b.type;if(s.dk!==k){s.dk=k;const w=2*Math.PI*b.f/this.sr,S=PurrEngine.sec,q=Math.max(.35,Math.min(12,b.q));s.dc=b.type===1?S(w,0,0,1,1.414,1):b.type===2?S(w,1,0,0,1.414,1):S(w,0,1/q,0,1/q,1);}return s.dc;}
 listen(s,x,m){const d=this.det(s);for(let c=0;c<2;c++)for(let i=0;i<m;i++){const v=x[c][i],z=s.zs,o=4+c*2,y=d[0]*v+z[o];z[o]=d[1]*v-d[3]*y+z[o+1];z[o+1]=d[2]*v-d[4]*y;x[c][i]=y;}}
 band(s,x,m){const b=s.t,sr=this.sr,ms=b.ch>=3,E=PurrEngine;if(ms)for(let i=0;i<m;i++){const l=x[0][i],r=x[1][i];x[0][i]=(l+r)/2;x[1][i]=(l-r)/2;}const from=b.ch===2||b.ch===4?1:0,to=b.ch===1||b.ch===3?1:2;
  /* glide the knobs */ const gl=1-Math.exp(-m/sr/.012),first=!s.k;s.f=first?b.f:s.f*Math.pow(b.f/s.f,gl);s.q=first?b.q:s.q*Math.pow(b.q/s.q,gl);s.wet+=((b.on?1:0)-s.wet)*gl;const sc=this.g.scale/100;s.g+=(b.g*sc-s.g)*(first&&!s.seen?1:gl);s.seen=1;
  /* level of this range */ const needDet=(b.dyn&&E.hasDyn(b.type))||(b.drive>0&&E.hasDyn(b.type));let D=null;if(needDet){const d=this.det(s);D=[new Float64Array(m),new Float64Array(m)];let e=0;for(let c=from;c<to;c++)for(let i=0;i<m;i++){const v=x[c][i],z=s.zs,o=c*2,y=d[0]*v+z[o];z[o]=d[1]*v-d[3]*y+z[o+1];z[o+1]=d[2]*v-d[4]*y;D[c][i]=y;e+=y*y;}e/=m*(to-from);const t=(e>s.env?b.atk:b.rel)/1000;s.env+=(e-s.env)*(1-Math.exp(-m/sr/Math.max(.0005,t)));s.lvl=10*Math.log10(2*s.env+1e-12);}
  let dg=0;if(b.dyn&&E.hasDyn(b.type)&&s.lvl!==undefined){const o=b.dyn===1?s.lvl-b.thr:b.thr-s.lvl,k=6,over=o<=-k/2?0:o<k/2?(o+k/2)**2/(2*k):o;dg=Math.sign(b.range)*Math.min(Math.abs(b.range),over*(1-1/b.ratio));if(b.dyn===2&&s.lvl<-80)dg=0;dg*=sc>1?1:sc;}s.dg=dg;
  const g=(s.g+dg);const key=[s.f.toFixed(3),s.q.toFixed(4),g.toFixed(3),b.type,b.slope].join();if(key!==s.key){s.key=key;s.k=E.sections({type:b.type,f:s.f,q:s.q,slope:b.slope},g,sr);}
  const w=s.wet;s.wetNow=0;const K=s.k;let satD=null;if(b.drive>0&&D&&w>.001)satD=this.satur(s,D,from,to,m);
  if(w>1e-4)for(let c=from;c<to;c++)for(let i=0;i<m;i++){const d=x[c][i];let v=d;for(let j=0;j<K.length;j++){const k=K[j],o=(c*16+j)*2,z=s.z,y=k[0]*v+z[o];z[o]=k[1]*v-k[3]*y+z[o+1];z[o+1]=k[2]*v-k[4]*y;v=y;}if(satD)v+=satD[c][i];x[c][i]=d+(v-d)*w;}
  if(ms)for(let i=0;i<m;i++){const M=x[0][i],S=x[1][i];x[0][i]=M+S;x[1][i]=M-S;}}
 /* harmonics only: what the shaper adds to this range, level matched, so the EQ curve stays what you see */
 static get FIR(){if(!PurrEngine._f){const n=96,h=new Float64Array(n),i0=x=>{let a=1,t=1;for(let k=1;k<30;k++){t*=(x/2/k)**2;a+=t;}return a;};let sm=0;for(let i=0;i<n;i++){const x=i-(n-1)/2,u=2*x/(n-1),c=.118;h[i]=Math.sin(2*Math.PI*c*x)/(Math.PI*x)*i0(8*Math.sqrt(Math.max(0,1-u*u)))/i0(8);sm+=h[i];}for(let i=0;i<n;i++)h[i]/=sm;PurrEngine._f=h;}return PurrEngine._f;}
 satur(s,D,from,to,m){const b=s.t,E=PurrEngine,k=b.sat,h=E.FIR,G=Math.pow(10,(b.drive/100*(k===3?16:36))/20),mx=b.mix/100,o=[new Float64Array(m),new Float64Array(m)];if(!s.up)s.up=[0,1].map(()=>({u:new Float64Array(24),d:new Float64Array(96),pu:0,pd:0}));let ei=0,eo=0;
  for(let c=from;c<to;c++){const q=s.up[c];for(let i=0;i<m;i++){q.pu=(q.pu+23)%24;q.u[q.pu]=D[c][i]*G;for(let p=0;p<4;p++){let v=0;for(let t=0;t<24;t++)v+=h[t*4+p]*q.u[(q.pu+t)%24];v*=4;const l=s.sx[c],d=v-l,y=Math.abs(d)<1e-4?E.shape(k,(v+l)/2):(E.anti(k,v)-E.anti(k,l))/d;s.sx[c]=v;const lin=(v+l)/2;ei+=lin*lin;eo+=y*y;q.pd=(q.pd+95)%96;q.d[q.pd]=y*s.mkS-lin;}let y=0;for(let t=0;t<96;t++)y+=h[t]*q.d[(q.pd+t)%96];o[c][i]=y/G*mx;}}
  const a=1-Math.exp(-m/this.sr/.08);s.si+=(ei-s.si)*a;s.so+=(eo-s.so)*a;const t=s.so>1e-9?Math.min(8,Math.sqrt(s.si/s.so)):1;s.mkS+=(t-s.mkS)*a;s.wetNow=b.drive;return o;}
}
