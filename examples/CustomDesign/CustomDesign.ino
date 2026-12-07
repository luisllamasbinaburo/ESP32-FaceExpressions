// FaceExpressions (c) 2026 Luis Llamas, www.luisllamas.es. Apache License 2.0.
// Make your own expression by editing a preset. Every field morphs smoothly.
// Button A: toggle between Neutral and the custom design.
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);
bool custom = false;

faces::Design mischief() {
    faces::Design d = faces::Design::preset(faces::Expression::Happy);
    d.eyes[0] = d.eyes[1];                       // start from the "^" eye...
    d.eyes[1].shape = faces::EyeShape::Star;     // ...and a star on the right
    d.eyes[1].width = d.eyes[1].height = 44;
    d.brows[0] = {52, -44, 24, 18, 0, 5, 1};     // one angry brow
    d.mouth.shape = faces::MouthShape::Cat;
    d.mouth.width = 34; d.mouth.height = 9;
    d.mouth.tongue = 0;
    d.effects.sparkles = 0.8f;
    d.effects.sweat = 1;
    d.motion.roll = -8;
    d.motion.sway = 0.4f;
    return d;
}

void setup() {
    M5.begin();
    M5.Display.setRotation(1);
    if (!screen.begin()) while (true) delay(1000);
}

void loop() {
    M5.update();
    if (M5.BtnA.wasPressed()) {
        custom = !custom;
        if (custom) face.setDesign(mischief(), 600);
        else face.setExpression(faces::Expression::Neutral);
    }
    face.updateMicros(micros());
    screen.draw(face, faces::Theme::candy());
}
