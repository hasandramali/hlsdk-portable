#ifndef SVEN_UI_CONTROLS_H
#define SVEN_UI_CONTROLS_H

namespace SvenUI
{
struct TouchControls
{
 enum { Mouse1, Mouse2, Keyboard, Exit, Input, Control, Space, Use, Pad, Count };
 enum { None=-1, Up, Down, Right, Left };
 bool enabled;
 int fingers[Count];
 int direction;

 TouchControls(): enabled(false), direction(None)
 {
  for(int index=0;index<Count;++index) fingers[index]=-1;
 }
 void Release()
 {
  for(int index=0;index<Count;++index) fingers[index]=-1;
  direction=None;
 }
 void Toggle()
 {
  enabled=!enabled;
  if(!enabled) {
   for(int index=Control;index<Count;++index) fingers[index]=-1;
   direction=None;
  }
 }
 bool Visible(int control) const { return control>=0 && control<(enabled?Count:Control); }
 bool Busy() const
 {
  for(int index=0;index<Count;++index) if(fingers[index]>=0) return true;
  return false;
 }
 bool Press(int control,int finger)
 {
  if(finger<0 || !Visible(control) || fingers[control]>=0) return false;
  for(int index=0;index<Count;++index) if(fingers[index]==finger) return false;
  fingers[control]=finger;
  if(control==Input) Toggle();
  return true;
 }
 void Lift(int finger)
 {
  for(int index=0;index<Count;++index) if(fingers[index]==finger) {
   fingers[index]=-1;
   if(index==Pad) direction=None;
  }
 }
 void MovePad(float horizontal,float vertical)
 {
  if(!enabled || fingers[Pad]<0) return;
  float across=horizontal<0?-horizontal:horizontal, along=vertical<0?-vertical:vertical;
  if(across<.18f && along<.18f) { direction=None; return; }
  bool verticalAxis=along>=across;
  if((direction==Up || direction==Down) && across<along*1.25f) verticalAxis=true;
  if((direction==Left || direction==Right) && along<across*1.25f) verticalAxis=false;
  direction=verticalAxis ? (vertical<0?Up:Down) : (horizontal<0?Left:Right);
 }
 static void Bounds(int control,int width,int height,int &x,int &y,int &wide,int &tall)
 {
  float scale=height/480.f, margin=4*scale;
  if(control<Keyboard) {
   wide=tall=145.45454f*scale; x=control*(wide+margin); y=.00589054f*height;
  } else if(control==Keyboard) {
   wide=104*scale; tall=39*scale; x=.98970854f*width-wide; y=.01509316f*height;
  } else if(control==Exit || control==Input) {
   wide=tall=(control==Exit?65:50)*scale;
   x=.9760203f*width-wide-(control==Input?65*scale+margin:0); y=height-tall;
  } else if(control==Pad) {
   wide=tall=112.72727f*scale; x=.0630835f*width; y=.8889817f*height-tall;
  } else {
   wide=tall=52.727272f*scale; y=.82648075f*height-tall;
   x=.838836f*width+(control-Control)*(wide+margin)-wide;
  }
 }
};
}

#endif
