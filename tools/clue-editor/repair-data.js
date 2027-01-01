// Generated from opengltest/resources/clues by tools/clue-editor/seed.py
const REPAIR_DATA = {
  "targets": {
    "BSMT_Prop_Main_Ladder_281": {
      "label": "靠墙爬梯",
      "room": "大厅",
      "xyz": [
        0.14,
        -1.65,
        -3.0
      ]
    },
    "BSMT_Prop_Main_BrokenChair_283": {
      "label": "旧木椅",
      "room": "大厅",
      "xyz": [
        3.0,
        -2.38,
        -2.2
      ]
    },
    "BSMT_Prop_Main_Bucket_Leak_284": {
      "label": "漏水的铁桶",
      "room": "大厅",
      "xyz": [
        9.0,
        -2.58,
        -0.62
      ]
    },
    "BSMT_Prop_Main_Pallet_Boxes_291": {
      "label": "托盘上的纸箱",
      "room": "大厅",
      "xyz": [
        2.5,
        -2.32,
        -6.0
      ]
    },
    "BSMT_Prop_Main_Tarp_287": {
      "label": "蓝色篷布",
      "room": "大厅",
      "xyz": [
        13.2,
        -2.52,
        -3.6
      ]
    },
    "BSMT_Prop_Storage_Trunk_274": {
      "label": "旧皮箱",
      "room": "储藏室",
      "xyz": [
        6.2,
        -2.36,
        -9.5
      ]
    },
    "BSMT_Prop_Storage_Crates_275": {
      "label": "蓝色箱子",
      "room": "储藏室",
      "xyz": [
        4.9,
        -2.4,
        -9.55
      ]
    },
    "BSMT_Prop_Storage_BrokenChair_276": {
      "label": "断腿木椅",
      "room": "储藏室",
      "xyz": [
        2.4,
        -2.28,
        -12.6
      ]
    },
    "BSMT_Prop_Storage_Mattress_273": {
      "label": "旧床垫",
      "room": "储藏室",
      "xyz": [
        8.2,
        -1.8,
        -11.2
      ]
    },
    "BSMT_Prop_Storage_Pile_B_289": {
      "label": "成堆的杂物",
      "room": "储藏室",
      "xyz": [
        5.9,
        -2.44,
        -11.6
      ]
    },
    "BSMT_Prop_Workshop_Drum_277": {
      "label": "靠墙油桶",
      "room": "工坊",
      "xyz": [
        9.15,
        -2.15,
        -9.55
      ]
    },
    "BSMT_Furn_Workshop_Shelf_257": {
      "label": "金属货架",
      "room": "工坊",
      "xyz": [
        8.85,
        -1.65,
        -11.8
      ]
    },
    "BSMT_Furn_Electrical_MeterBank_258": {
      "label": "电表箱",
      "room": "配电间",
      "xyz": [
        17.92,
        -1.65,
        -11.0
      ]
    },
    "BSMT_Furn_Electrical_Disconnect_259": {
      "label": "隔离开关",
      "room": "配电间",
      "xyz": [
        14.2,
        -1.75,
        -12.3
      ]
    },
    "BSMT_Furn_Electrical_Cabinet_1_270": {
      "label": "左侧配电柜",
      "room": "配电间",
      "xyz": [
        15.3,
        -1.65,
        -13.84
      ]
    },
    "BSMT_Furn_Electrical_Cabinet_3_272": {
      "label": "右侧配电柜",
      "room": "配电间",
      "xyz": [
        17.1,
        -1.65,
        -13.84
      ]
    }
  },
  "defaults": {
    "clue_music_box": {
      "id": "music_box",
      "target": "BSMT_Prop_Main_Pallet_Boxes_291",
      "method": "hold",
      "symptom": "纸箱震颤",
      "hint": "沿着破口压紧纸箱，直到里面不再发响。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "",
      "needs": [],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/clue_music_box.wav",
      "filename": "clue_music_box.wav"
    },
    "sound_unanswered_phone": {
      "id": "phone_ringing",
      "target": "BSMT_Prop_Workshop_Drum_277",
      "method": "code",
      "symptom": "桶盖卡死",
      "hint": "桶沿刻了四个数字 0444。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "0444",
      "needs": [],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_unanswered_phone.wav",
      "filename": "sound_unanswered_phone.wav"
    },
    "sound_rainy_argument": {
      "id": "breaker",
      "target": "BSMT_Furn_Electrical_Disconnect_259",
      "method": "part",
      "symptom": "触点烧坏",
      "hint": "电表箱里还有一枚保险丝。",
      "seconds": 2,
      "part": "保险丝",
      "source": "BSMT_Furn_Electrical_MeterBank_258",
      "code": "",
      "needs": [],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_rainy_argument.wav",
      "filename": "sound_rainy_argument.wav"
    },
    "sound_locked_outside": {
      "id": "storage_locked",
      "target": "BSMT_Prop_Storage_Crates_275",
      "method": "code",
      "symptom": "箱盖上锁",
      "hint": "箱锁刻着 4、72、6，依次连起来。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "4726",
      "needs": [
        "breaker",
        "furniture_shift"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_locked_outside.wav",
      "filename": "sound_locked_outside.wav"
    },
    "sound_scream_cut": {
      "id": "vent_scream",
      "target": "BSMT_Furn_Workshop_Shelf_257",
      "method": "hold",
      "symptom": "货架震颤",
      "hint": "把松脱的层板压回凹槽。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "",
      "needs": [
        "breaker",
        "photo_changed"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_scream_cut.wav",
      "filename": "sound_scream_cut.wav"
    },
    "sound_glass_break": {
      "id": "furniture_shift",
      "target": "BSMT_Prop_Main_BrokenChair_283",
      "method": "part",
      "symptom": "椅背松脱",
      "hint": "蓝色篷布下有备用螺丝。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Tarp_287",
      "code": "",
      "needs": [
        "breaker"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_glass_break.wav",
      "filename": "sound_glass_break.wav"
    },
    "sound_dragging": {
      "id": "photo_changed",
      "target": "BSMT_Prop_Main_Ladder_281",
      "method": "hold",
      "symptom": "横杆松动",
      "hint": "扶正梯子，拧紧松动的横杆。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_BrokenChair_283",
      "code": "",
      "needs": [],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_dragging.wav",
      "filename": "sound_dragging.wav"
    },
    "sound_emergency_dial": {
      "id": "emergency_call",
      "target": "BSMT_Prop_Storage_BrokenChair_276",
      "method": "part",
      "symptom": "椅腿断裂",
      "hint": "在旧床垫边寻找短木条。",
      "seconds": 1.8,
      "part": "木条",
      "source": "BSMT_Prop_Storage_Mattress_273",
      "code": "",
      "needs": [
        "phone_ringing",
        "radio_auto"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_emergency_dial.wav",
      "filename": "sound_emergency_dial.wav"
    },
    "sound_reversed_lullaby": {
      "id": "radio_auto",
      "target": "BSMT_Furn_Electrical_MeterBank_258",
      "method": "code",
      "symptom": "表盘乱跳",
      "hint": "电表上最后一次读数是0141。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "0141",
      "needs": [
        "breaker"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_reversed_lullaby.wav",
      "filename": "sound_reversed_lullaby.wav"
    },
    "sound_confession_tape": {
      "id": "confession_tape",
      "target": "BSMT_Prop_Storage_Trunk_274",
      "method": "part",
      "symptom": "皮箱内有响动",
      "hint": "在成堆的杂物里找到磁带，装回皮箱里的机器。",
      "seconds": 2,
      "part": "磁带",
      "source": "BSMT_Prop_Storage_Pile_B_289",
      "code": "",
      "needs": [
        "breaker",
        "music_box",
        "phone_ringing",
        "photo_changed",
        "clock_stopped",
        "furniture_shift",
        "radio_auto",
        "vent_scream",
        "storage_locked",
        "emergency_call"
      ],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/sound_confession_tape.wav",
      "filename": "sound_confession_tape.wav"
    },
    "clue_stopped_clock": {
      "id": "clock_stopped",
      "target": "BSMT_Prop_Main_Bucket_Leak_284",
      "method": "hold",
      "symptom": "铁桶漏水",
      "hint": "压住裂缝，等滴水声停下。",
      "seconds": 2,
      "part": "螺丝",
      "source": "BSMT_Prop_Main_Ladder_281",
      "code": "",
      "needs": [],
      "minimum": 0,
      "wav": "../../opengltest/resources/clues/audio/clue_stopped_clock.wav",
      "filename": "clue_stopped_clock.wav"
    }
  }
};
