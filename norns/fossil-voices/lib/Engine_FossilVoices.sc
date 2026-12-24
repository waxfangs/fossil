// FOSSIL VOICES - what a sculpture sounds like.
// Four sculptures at once, each with up to six towers: slow warm tones whose overtones come from how bumpy the edge is.
// Notes for the melodies, one room around everything, and a limiter at the very end so it never gets too loud.
Engine_FossilVoices : CroneEngine {
	var mixBus, roomBus, voices, room, last, towers;

	*new { arg context, doneCallback;
		^super.new(context, doneCallback);
	}

	alloc {
		var server = context.server;

		SynthDef(\fossilTower, { arg out, wetOut, gate = 1, freq = 110, amp = 0, pan = 0, fall = 6;
			var lev = \lev.kr([0, 0, 0, 0, 0, 0], 2);
			var env = Env.asr(2.5, 1, fall, [2, -3]).kr(2, gate);
			var f = freq.lag(0.5);
			var drift = LFNoise2.kr(0.09).range(0.12, 0.5);
			var swell = LFNoise2.kr(0.07).range(0.7, 1);
			var sig, air;
			// two of each, a hair apart, so it slowly beats against itself
			sig = SinOsc.ar([f, f + drift], Rand(0, 6)).sum * 0.5;
			sig = sig + (SinOsc.ar(f * 2, Rand(0, 6)) * 0.16);
			sig = sig + Mix.fill(6, { |i|
				var h = i + 2;
				SinOsc.ar((f * h + (drift * i * 0.3)).min(9000), Rand(0, 6)) * lev[i] * LFNoise2.kr(0.11 + (i * 0.017)).range(0.5, 1) / (1 + (i * 0.3))
			});
			air = BPF.ar(PinkNoise.ar, (f * 2).clip(100, 6000), 0.08) * 0.35;
			sig = ((sig + air) * 0.8).tanh;
			// low ones a little louder, the way ears like it
			sig = sig * swell * env * amp.lag(1.5) * (220 / f.max(90)).pow(0.4) * 0.32;
			sig = Pan2.ar(sig, pan.lag(1.5));
			Out.ar(out, sig);
			Out.ar(wetOut, sig * 0.6);
		}).add;

		SynthDef(\fossilNote, { arg out, wetOut, freq = 440, amp = 0.3, pan = 0, attack = 0.05, decay = 3;
			var lev = \lev.kr([0, 0, 0, 0, 0, 0]);
			var env = EnvGen.kr(Env.perc(attack, decay, 1, -4), doneAction: 2);
			var sig;
			sig = SinOsc.ar([freq, freq + 0.35], Rand(0, 6)).sum * 0.5;
			sig = sig + Mix.fill(6, { |i|
				var h = i + 2;
				SinOsc.ar((freq * h).min(10000), Rand(0, 6)) * (lev[i] + (0.12 / h)) * EnvGen.kr(Env.perc(attack, decay / (1 + (i * 0.5)), 1, -4)) / (1 + (i * 0.3))
			});
			sig = (sig * 0.8).tanh * env * amp * (330 / freq.max(110)).pow(0.35) * 0.4;
			sig = Pan2.ar(sig, pan);
			Out.ar(out, sig);
			Out.ar(wetOut, sig * 0.9);
		}).add;

		SynthDef(\fossilRoom, { arg in, out, amount = 0.5;
			// four long echoes that feed each other, slowly bending: a warm hall
			var src = In.ar(in, 2), fb, d, net, sum;
			src = LeakDC.ar(src);
			4.do({ |i| src = AllpassN.ar(src, 0.05, [0.0113, 0.0131] * (i * 0.55 + 1), 0.6) });
			fb = LocalIn.ar(4);
			d = [0.0971, 0.1193, 0.1433, 0.1721];
			net = 4.collect({ |i|
				var o = [[1, 1, 1, 1], [1, -1, 1, -1], [1, 1, -1, -1], [1, -1, -1, 1]].at(i);
				((fb * o).sum * 0.5) + src[i % 2]
			});
			net = 4.collect({ |i| DelayC.ar(net[i], 0.2, d[i] - ControlDur.ir + (SinOsc.kr(0.11 + (i * 0.037), i) * 0.0009)) });
			net = LPF.ar(HPF.ar(net, 70), 3600) * 0.87;
			LocalOut.ar(net);
			sum = [net[0] + net[2], net[1] + net[3]] * 0.5;
			Out.ar(out, sum * amount.lag(0.3));
		}).add;

		SynthDef(\fossilOut, { arg in, out, level = 0.8;
			var sig = LeakDC.ar(In.ar(in, 2)) * level.lag(0.3);
			sig = Limiter.ar(sig, 0.7, 0.02);
			Out.ar(out, sig);
		}).add;

		server.sync;

		mixBus = Bus.audio(server, 2);
		roomBus = Bus.audio(server, 2);
		voices = Group.new(context.xg);
		room = Synth.new(\fossilRoom, [\in, roomBus, \out, mixBus], voices, \addAfter);
		last = Synth.new(\fossilOut, [\in, mixBus, \out, context.out_b], room, \addAfter);
		towers = Array.newClear(24);

		// sculpture 0-3, tower 0-5, freq, amp, pan, six overtones
		this.addCommand("tower", "iifffffffff", { arg msg;
			var i = (msg[1].asInteger.clip(0, 3) * 6) + msg[2].asInteger.clip(0, 5);
			if(msg[4] > 0, {
				if(towers[i].isNil, {
					towers[i] = Synth.new(\fossilTower, [\out, mixBus, \wetOut, roomBus, \freq, msg[3], \amp, msg[4], \pan, msg[5]], voices);
				}, {
					towers[i].set(\freq, msg[3], \amp, msg[4], \pan, msg[5]);
				});
				towers[i].setn(\lev, msg[6..11]);
			}, {
				if(towers[i].notNil, { towers[i].set(\fall, 4, \gate, 0); towers[i] = nil });
			});
		});

		// sculpture, seconds: all its towers fade away
		this.addCommand("fade", "if", { arg msg;
			var s = msg[1].asInteger.clip(0, 3) * 6;
			6.do({ |k|
				var i = s + k;
				if(towers[i].notNil, { towers[i].set(\fall, msg[2], \gate, 0); towers[i] = nil });
			});
		});

		// freq, amp, pan, attack, decay, six overtones
		this.addCommand("note", "fffffffffff", { arg msg;
			var n = Synth.new(\fossilNote, [\out, mixBus, \wetOut, roomBus, \freq, msg[1], \amp, msg[2], \pan, msg[3], \attack, msg[4], \decay, msg[5]], voices);
			n.setn(\lev, msg[6..11]);
		});

		this.addCommand("level", "f", { arg msg; last.set(\level, msg[1]) });
		this.addCommand("room", "f", { arg msg; room.set(\amount, msg[1]) });
	}

	free {
		voices.free;
		room.free;
		last.free;
		roomBus.free;
		mixBus.free;
	}
}
