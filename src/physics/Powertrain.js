import { clamp } from '../core/math.js';

// Parâmetros de jogabilidade em SI. As trocas usam bandas separadas para evitar
// alternância constante em ladeiras. O mesmo estado alimenta som, HUD e tração.
const profile = (mass, accel, top, brake, agility, roll) => ({ mass, accel, top, brake, agility, roll });
export const handling = {
  hatch:  profile(1050, 9.8, 35, 14, 1.10, 0.92),
  sedan:  profile(1440, 10.2, 39, 14, 1, 1),
  taxi:   profile(1510, 9.4, 37, 13, 0.98, 1.05),
  coupe:  profile(1320, 13.5, 46, 16, 1.12, 0.68),
  pickup: profile(1940, 8.8, 34, 12, 0.91, 1.18),
  suv:    profile(1850, 9.2, 36, 12.5, 0.94, 1.3),
  van:    profile(2360, 7.2, 30, 11, 0.82, 1.45),
};
const ratios = [0, 0.25, 0.44, 0.64, 0.84, 1.07];

export function transmission(v, dt, throttle) {
  const setup = handling[v.type] || handling.sedan;
  const speed = Math.abs(v.speed) / setup.top;
  const shiftPoint = 0.74 + 0.22 * throttle;
  let gear = v.gear || 1;
  v.shiftTime = Math.max(0, (v.shiftTime || 0) - dt);
  if (v.speed < -0.1) gear = -1;
  else if (v.speed < 0.1 || gear < 0) gear = 1;
  else if (!v.shiftTime) {
    if (gear < 5 && speed > ratios[gear] * shiftPoint) gear++;
    else if (gear > 1 && speed < ratios[gear - 1] * (shiftPoint - 0.24)) gear--;
  }
  if (gear !== v.gear && v.gear > 0 && gear > 0) v.shiftTime = 0.17;
  v.gear = gear;
  const revs = gear < 0 ? Math.abs(v.speed) / 10 : speed / ratios[gear];
  v.rpm = clamp(850 + 5350 * revs + 400 * throttle, 850, 6800);
  return setup;
}
