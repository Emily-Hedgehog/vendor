import * as THREE from 'three';
import {GLTFLoader} from 'three/addons/loaders/GLTFLoader.js';
import {OrbitControls} from 'three/addons/controls/OrbitControls.js';
import {TransformControls} from 'three/addons/controls/TransformControls.js';
import {zipSync,strToU8} from 'fflate';
window.Libs={THREE,GLTFLoader,OrbitControls,TransformControls,zipSync,strToU8};
