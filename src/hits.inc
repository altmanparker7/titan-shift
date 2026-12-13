// form, clip, hit window (s of the clip), mode (0 sweep, 1 shot, 2 around), reach (cm), weapon (1 hammer, 2 sword, 3 crossbow), the second its making begins (NOTES 55)
{ 780, 115984, 0.97f, 1.23f, 0, 2000.f, 0, 0.f, 0 },          // War Hammer: punch / slash
{ 780, 115985, 2.33f, 2.93f, 0, 2300.f, 0, 0.f, 0 },          // leaping strike
{ 780, 115986, 3.38f, 3.44f, 0, 0.f, 2, 0.f, 5 },             // makes the sword: the game creates it 3.40 s into the clip (action 9Fh), hammer 3.28 s, crossbow 3.33 s; whoever walks off earlier has none
{ 780, 115987, 3.26f, 3.32f, 0, 0.f, 1, 0.f, 6 },             // makes the hammer
{ 780, 115988, 3.31f, 3.37f, 0, 0.f, 3, 0.f, 3 },             // makes the crossbow
{ 780, 115989, 3.00f, 3.20f, 0, 2400.f, 2, 0.85f, 0 },        // sword strike
{ 780, 115990, 3.17f, 3.25f, 1, 30000.f, 3, 1.00f, 0 },       // aimed crossbow shot
{ 780, 115998, 5.75f, 6.13f, 0, 3000.f, 1, 1.30f, 6 },
{ 780, 116001, 3.40f, 3.48f, 1, 30000.f, 0, 0.f, 7 },         // throws a spear
{ 780, 116003, 3.77f, 4.50f, 2, 5500.f, 0, 0.f, 0 },          // crystal field
{ 780, 116005, 3.95f, 4.30f, 0, 2900.f, 0, 0.f, 0 },          // hammer swings
{ 780, 116006, 4.38f, 4.60f, 0, 2900.f, 0, 0.f, 0 },
{ 780, 116007, 5.50f, 5.75f, 0, 2900.f, 0, 0.f, 0 },
{ 780, 116008, 5.75f, 6.13f, 0, 3000.f, 1, 1.30f, 6 },        // hammer slam
{ 780, 116010, 5.50f, 5.75f, 0, 2900.f, 0, 0.f, 0 },
{ 780, 116014, 0.73f, 0.80f, 1, 30000.f, 0, 0.f, 0 },         // quick crossbow shots
{ 780, 116015, 0.42f, 0.50f, 1, 30000.f, 0, 0.f, 0 },
{ 780, 116016, 1.50f, 1.58f, 1, 30000.f, 0, 0.f, 0 },
{ 780, 116017, 2.65f, 3.05f, 2, 4000.f, 0, 0.f, 0 },          // crystal spikes
{ 780, 116018, 2.40f, 3.35f, 2, 4000.f, 0, 0.f, 0 },
// The other forms: only what their own state records do not say, by STATE (build 162). First second < 0: nothing is struck here, the throw follows in the next state. Mode 3 = hail of stones in a wedge, 4 = one thrown rock.
{ 730, 434800, -1.f, -1.f, 4, 30000.f, 0, 0.f, 0 },           // picks a rock up (1.50 s)
{ 730, 434810, 5.67f, 6.10f, 4, 30000.f, 0, 0.f, 0 },         // .. throws it
{ 730, 434820, 2.67f, 3.00f, 4, 30000.f, 0, 0.f, 0 },         // .. and a second one, when nothing else is asked for
{ 730, 434900, -1.f, -1.f, 4, 30000.f, 0, 0.f, 0 },
{ 730, 434910, 4.17f, 4.50f, 4, 30000.f, 0, 0.f, 0 },
{ 730, 435000, -1.f, -1.f, 3, 20000.f, 0, 0.f, 0 },
{ 730, 435010, 3.60f, 4.00f, 3, 20000.f, 0, 0.f, 0 },         // leaves the hand at 3.75 s, three impacts up to 5.50 s
{ 730, 435050, -1.f, -1.f, 3, 20000.f, 0, 0.f, 0 },
{ 730, 435060, 4.00f, 4.50f, 3, 20000.f, 0, 0.f, 0 },         // leaves the hand at 4.20 s, three impacts up to 6.17 s
{ 730, 435100, 3.80f, 4.10f, 3, 16000.f, 0, 0.f, 0 },         // both hands, leaves them at 3.93 s
{ 730, 1949584973, 3.80f, 4.10f, 3, 16000.f, 0, 0.f, 0 },
{ 730, 435300, 2.33f, 6.33f, 2, 2600.f, 0, 0.f, 0 },
{ 700, 2126107256, 3.67f, 6.00f, 2, 9000.f, 0, 0.f, 0 },      // steam from the whole body: everything around him
{ 700, 619850122, 3.67f, 6.00f, 2, 9000.f, 0, 0.f, 0 },
{ 700, 1750828862, 11.67f, 13.0f, 2, 8000.f, 0, 0.f, 0 },
{ 760, 465100, 1.10f, 2.10f, 1, 25000.f, 0, 0.f, 0 },         // the guns on the Cart's back
{ 760, 521465829, 1.02f, 1.10f, 1, 30000.f, 0, 0.f, 0 },
{ 760, 1975930271, 1.02f, 1.10f, 1, 30000.f, 0, 0.f, 0 },
{ 760, (int)2778937641u, 1.02f, 1.10f, 1, 30000.f, 0, 0.f, 0 },
{ 760, (int)2698435466u, 1.03f, 1.11f, 1, 30000.f, 0, 0.f, 0 },
