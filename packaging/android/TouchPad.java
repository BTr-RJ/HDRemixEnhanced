package org.ssf2t.hdremix.dev;

import android.content.Context;
import android.graphics.Canvas;
import android.graphics.Paint;
import android.graphics.Path;
import android.graphics.Typeface;
import android.util.SparseBooleanArray;
import android.view.MotionEvent;
import android.view.View;
import android.view.WindowInsets;

final class TouchPad extends View {
    private static final int UP=1, DOWN=2, LEFT=4, RIGHT=8, START=16, BACK=32;
    private static final int A=0x1000, B=0x2000, X=0x4000, Y=0x8000;
    // The game acts on the digital shoulder bits (LB/RB), not on trigger axes.
    private static final int LB=0x0100, RB=0x0200;
    private static final float[] COMPASS_X = {1f, .7071068f, 0f, -.7071068f, -1f, -.7071068f, 0f, .7071068f};
    private static final float[] COMPASS_Y = {0f, .7071068f, 1f, .7071068f, 0f, -.7071068f, -1f, -.7071068f};
    private static final int[] DIRECTIONS={RIGHT,RIGHT|DOWN,DOWN,DOWN|LEFT,LEFT,LEFT|UP,UP,UP|RIGHT};
    private final Paint paint=new Paint(Paint.ANTI_ALIAS_FLAG);
    private final Path arrow=new Path();
    private final SparseBooleanArray actionPointers=new SparseBooleanArray();
    private final Button[] actions={new Button("X",X),new Button("Y",Y),new Button("LB",LB),
        new Button("A",A),new Button("B",B),new Button("RB",RB)};
    private final Button start=new Button("START",START), back=new Button("BACK",BACK);
    private float radius,padRadius,homePadX,homePadY,padX,padY,stickX,stickY;
    private int directionPointer=-1,held;
    private int insetLeft,insetTop,insetRight,insetBottom;
    private float controlScale = 1f, horizontalOffset, stickLift, buttonLift, opacity = 1f;
    private boolean leftHanded;

    TouchPad(Context context) {
        super(context); setFocusable(false);
        paint.setTextAlign(Paint.Align.CENTER);
        paint.setTypeface(Typeface.create(Typeface.DEFAULT,Typeface.BOLD));
        setContentDescription("Eight-way arcade stick and six action buttons");
    }

    void applyLayout(int size, int horizontal, int stickHeight, int buttonsHeight, int transparency,
                     boolean mirror) {
        cancelTouches();
        controlScale = size / 100f;
        horizontalOffset = horizontal / 100f;
        stickLift = stickHeight / 100f;
        buttonLift = buttonsHeight / 100f;
        opacity = transparency / 100f;
        leftHanded = mirror;
        layoutControls(getWidth(), getHeight());
    }
    @Override public WindowInsets onApplyWindowInsets(WindowInsets insets) {
        android.graphics.Insets safe=insets.getInsets(WindowInsets.Type.systemBars()|WindowInsets.Type.displayCutout());
        insetLeft=safe.left;insetTop=safe.top;insetRight=safe.right;insetBottom=safe.bottom;
        layoutControls(getWidth(),getHeight());return insets;
    }
    @Override protected void onSizeChanged(int w,int h,int oldW,int oldH) {
        super.onSizeChanged(w,h,oldW,oldH);cancelTouches();layoutControls(w,h);
    }
    private void layoutControls(int w,int h) {
        if(w<=0||h<=0)return;
        float density=getResources().getDisplayMetrics().density;
        // 56 dp instead of 68 dp; targets remain at least 48 dp.
        float safeWidth = w - insetLeft - insetRight;
        float safeHeight = h - insetTop - insetBottom;
        if (safeWidth <= 0f || safeHeight <= 0f) return;
        float middle = insetLeft + safeWidth / 2f;
        radius = Math.min(safeWidth * .065f, Math.min(safeHeight * .12f,
            Math.max(24f * density, Math.min(28f * density, Math.min(w * .055f, h * .085f)) * controlScale)));
        padRadius = Math.min(58f * density * controlScale, safeHeight * .19f);
        float margin = 14f * density;
        float bottom = h - insetBottom - margin;
        float inward = horizontalOffset * safeWidth * .15f;
        float stickCenter = Math.min(insetLeft + margin + padRadius + inward, middle - padRadius);
        homePadX = mirrorX(stickCenter, middle);
        homePadY = Math.max(insetTop + padRadius, bottom - padRadius - stickLift * safeHeight * .28f);
        if(directionPointer==-1){padX=homePadX;padY=homePadY;}
        float spacing=radius*2.3f;
        float right = Math.max(w - insetRight - margin - inward, middle + radius * 2f + spacing * 2f);
        float actionBottom = Math.max(insetTop + radius * 2f + spacing, bottom - buttonLift * safeHeight * .28f);
        for (int i = 0; i < actions.length; ++i) {
            actions[i].place(mirrorX(right - radius - (2 - i % 3) * spacing, middle),
                actionBottom - radius - (1 - i / 3) * spacing, radius, radius);
        }
        float top=insetTop+margin+24f*density;
        start.place(w/2f+radius*1.55f,top,radius*1.28f,radius*.52f);
        back.place(w/2f-radius*1.55f,top,start.halfWidth,start.halfHeight);
        start.minHalfTarget=back.minHalfTarget=24f*density;invalidate();
    }

    private float mirrorX(float x, float middle) {
        return leftHanded ? 2f * middle - x : x;
    }

    private void paintColor(int color) {
        paint.setColor(color);
        paint.setAlpha(Math.round((color >>> 24) * opacity));
    }
    @Override protected void onDraw(Canvas canvas) {
        super.onDraw(canvas);
        for(Button b:actions)drawButton(canvas,b);drawButton(canvas,start);drawButton(canvas,back);
        paint.setStyle(Paint.Style.FILL);paintColor(0x70111820);
        canvas.drawCircle(padX,padY,padRadius,paint);
        paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(Math.max(1f,radius*.035f));paintColor(0xA6E6EDF7);
        canvas.drawCircle(padX,padY,padRadius,paint);
        for(int i=0;i<DIRECTIONS.length;++i){
            float angle=i*45f;
            float x=padX+COMPASS_X[i]*padRadius*.71f,y=padY+COMPASS_Y[i]*padRadius*.71f;
            paintColor((held&15)==DIRECTIONS[i]?0xFFFFFFFF:0xA6E6EDF7);
            paint.setStrokeCap(Paint.Cap.ROUND);paint.setStrokeJoin(Paint.Join.ROUND);paint.setStrokeWidth(radius*.065f);
            float size=padRadius*.085f;
            canvas.save();canvas.translate(x,y);canvas.rotate(angle);
            arrow.reset();arrow.moveTo(-size,-size);arrow.lineTo(size,0);arrow.lineTo(-size,size);
            canvas.drawPath(arrow,paint);canvas.restore();
        }
        paint.setStyle(Paint.Style.FILL);paintColor(directionPointer==-1?0xA0111820:0xD74378AB);
        canvas.drawCircle(padX+stickX,padY+stickY,padRadius*.27f,paint);
        paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(Math.max(1f,radius*.035f));paintColor(0xC8E6EDF7);
        canvas.drawCircle(padX+stickX,padY+stickY,padRadius*.27f,paint);
    }
    interface UiTouchTarget {
        int IGNORED = 0;
        int EXCLUSIVE = 2;
        int update(float x, float y, boolean begin, boolean pressed);
    }

    private UiTouchTarget uiTouchTarget;
    private int uiPointer = -1;
    private boolean uiExclusive;

    void setUiTouchTarget(UiTouchTarget target) {
        uiTouchTarget = target;
    }

    @Override public boolean onTouchEvent(MotionEvent event) {
        int action=event.getActionMasked();
        if(action==MotionEvent.ACTION_CANCEL){cancelTouches();return true;}
        if (action == MotionEvent.ACTION_DOWN &&
                (uiPointer != -1 || held != 0 || directionPointer != -1 || actionPointers.size() != 0)) {
            cancelTouches();
        }
        boolean down = action == MotionEvent.ACTION_DOWN || action == MotionEvent.ACTION_POINTER_DOWN;
        int actionIndex = event.getActionIndex();
        if (down && uiPointer == -1 && uiTouchTarget != null) {
            int routing = uiTouchTarget.update(event.getX(actionIndex), event.getY(actionIndex), true, true);
            if (routing != UiTouchTarget.IGNORED) {
                uiExclusive = routing == UiTouchTarget.EXCLUSIVE;
                if (uiExclusive && (held != 0 || directionPointer != -1 || actionPointers.size() != 0)) {
                    cancelTouches();
                }
                uiPointer = event.getPointerId(actionIndex);
                if (uiExclusive) return true;
            }
        } else if (uiPointer != -1) {
            int index = event.findPointerIndex(uiPointer);
            boolean exclusive = uiExclusive;
            if (index != -1) {
                boolean released = action == MotionEvent.ACTION_UP ||
                        (action == MotionEvent.ACTION_POINTER_UP && index == actionIndex);
                uiTouchTarget.update(event.getX(index), event.getY(index), false, !released);
                if (released) {
                    uiPointer = -1;
                    uiExclusive = false;
                }
            }
            if (exclusive) return true;
        }
        if(radius<=0f)return true;
        int oldHeld = held;
        int oldDirectionPointer = directionPointer;
        float oldPadX = padX, oldPadY = padY, oldStickX = stickX, oldStickY = stickY;
        if(down && event.getPointerId(actionIndex) != uiPointer){
            int index=event.getActionIndex(),id=event.getPointerId(index);
            float x=event.getX(index),y=event.getY(index);
            boolean onStickSide = (x < (getWidth() + insetLeft - insetRight) / 2f) != leftHanded;
            if(directionPointer==-1&&onStickSide&&buttonsAt(x,y)==0){
                directionPointer=id;
                // The visible pad responds to taps; elsewhere on the left,
                // the first touch anchors a neutral floating stick.
                if(Math.hypot(x-padX,y-padY)>padRadius*1.2f){padX=x;padY=y;}
            }else actionPointers.put(id,true);
        }
        int lifted=action==MotionEvent.ACTION_UP||action==MotionEvent.ACTION_POINTER_UP
            ?event.getPointerId(event.getActionIndex()):-1;
        int next=0;stickX=stickY=0f;
        for(int index=0;index<event.getPointerCount();++index){
            int id=event.getPointerId(index);if(id==lifted||id==uiPointer)continue;
            float x=event.getX(index),y=event.getY(index);
            if(id==directionPointer){
                float dx=x-padX,dy=y-padY,distance=(float)Math.hypot(dx,dy);
                float scale=distance>0f?Math.min(1f,padRadius*.43f/distance):0f;
                stickX=dx*scale;stickY=dy*scale;
                if(distance>padRadius*.17f){
                    int sector=((int)Math.floor(Math.atan2(dy,dx)/(Math.PI/4)+.5)+8)%8;
                    next|=DIRECTIONS[sector];
                }
            }else if(actionPointers.get(id))next|=buttonsAt(x,y);
        }
        if(lifted!=-1){
            actionPointers.delete(lifted);
            if(lifted==directionPointer){directionPointer=-1;padX=homePadX;padY=homePadY;}
        }
        if(action==MotionEvent.ACTION_UP)performClick();
        if(next!=held){held=next;MainActivity.updateTouch(held,false);}
        if (oldHeld != held || oldDirectionPointer != directionPointer || padX != oldPadX ||
            padY != oldPadY || stickX != oldStickX || stickY != oldStickY) {
            postInvalidateOnAnimation();
        }
        // Retain the stream even if the first finger lands away from the stick
        // space: subsequent fingers must still reach this view, not SDL mouse.
        return true;
    }
    @Override public boolean performClick(){super.performClick();return true;}
    void cancelTouches(){
        if (uiPointer != -1) {
            uiTouchTarget.update(0, 0, false, false);
            uiPointer = -1;
            uiExclusive = false;
        }
        MainActivity.updateTouch(0,true);held=0;directionPointer=-1;actionPointers.clear();
        stickX=stickY=0f;padX=homePadX;padY=homePadY;invalidate();
    }
    private int buttonsAt(float x,float y){
        if(start.hit(x,y))return START;if(back.hit(x,y))return BACK;
        for(Button b:actions)if(b.hit(x,y))return b.mask;return 0;
    }
    private void drawButton(Canvas canvas,Button b){
        boolean pressed=(held&b.mask)!=0;float corner=b.halfHeight*.55f;
        paint.setStyle(Paint.Style.FILL);paintColor(pressed?0xD74378AB:0x9A111820);
        canvas.drawRoundRect(b.x-b.halfWidth,b.y-b.halfHeight,b.x+b.halfWidth,b.y+b.halfHeight,corner,corner,paint);
        paint.setStyle(Paint.Style.STROKE);paint.setStrokeWidth(Math.max(1f,radius*.03f));paintColor(pressed?0xFFFFFFFF:0x8DE6EDF7);
        canvas.drawRoundRect(b.x-b.halfWidth,b.y-b.halfHeight,b.x+b.halfWidth,b.y+b.halfHeight,corner,corner,paint);
        paint.setStyle(Paint.Style.FILL);paint.setTextSize(b.halfHeight*(b.label.length()>2?.9f:.83f));paintColor(0xFFF1F5FA);
        canvas.drawText(b.label,b.x,b.y-(paint.ascent()+paint.descent())/2f,paint);
    }
    private static final class Button {
        final String label;final int mask;float x,y,halfWidth,halfHeight,minHalfTarget;
        Button(String label,int mask){this.label=label;this.mask=mask;}
        void place(float x,float y,float w,float h){this.x=x;this.y=y;halfWidth=w;halfHeight=h;}
        boolean hit(float x,float y){return Math.abs(x-this.x)<=Math.max(halfWidth,minHalfTarget)
            &&Math.abs(y-this.y)<=Math.max(halfHeight,minHalfTarget);}
    }
}
