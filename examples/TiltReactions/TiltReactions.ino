// FaceExpressions (c) 2026 Luis Llamas, www.luisllamas.es. Apache License 2.0.
// A face that reacts to the IMU: tilt the device and it looks that way,
// shake it and it gets dizzy, leave it alone and it falls asleep. Button A: surprise!
#include <M5Unified.h>
#include <FaceExpressions.h>
#include <FaceExpressionsM5.h>

faces::Face face;
faces::M5Screen screen(M5.Display);
uint32_t lastMoved = 0, dizzyUntil = 0, surprisedUntil = 0;
float gx = 0, gy = 0;

void setup() {
    M5.begin();
    M5.Display.setRotation(1);
    if (!screen.begin()) while (true) delay(1000);
    face.setExpression(faces::Expression::Happy);
}

void loop() {
    M5.update();
    const uint32_t now = millis();
    float ax = 0, ay = 0, az = 0;
    if (M5.Imu.getAccel(&ax, &ay, &az)) {
        // Low-pass the tilt so the eyes do not jitter.
        gx += (constrain(ay * 2.0f, -1.0f, 1.0f) - gx) * 0.2f;
        gy += (constrain(-ax * 2.0f, -1.0f, 1.0f) - gy) * 0.2f;
        const float g = sqrtf(ax * ax + ay * ay + az * az);
        if (fabsf(g - 1) > 0.15f || fabsf(gx) > 0.2f || fabsf(gy) > 0.2f) lastMoved = now;
        if (g > 2.2f) dizzyUntil = now + 3000; // strong shake
    }
    face.lookAt(gx, gy);

    faces::Expression wanted = faces::Expression::Happy;
    if (M5.BtnA.wasPressed()) { lastMoved = now; surprisedUntil = now + 1500; }
    if (now < surprisedUntil) wanted = faces::Expression::Surprised;
    else if (now < dizzyUntil) wanted = faces::Expression::Dizzy;
    else if (now - lastMoved > 20000) wanted = faces::Expression::Sleepy;
    else if (now - lastMoved > 10000) wanted = faces::Expression::Bored;
    if (wanted != face.expression()) face.setExpression(wanted, 600);

    face.updateMicros(micros());
    screen.draw(face, faces::Theme::night());
}
