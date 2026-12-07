"""Convert local Tito media into endian-defined meshes, BMP and PCM WAV.

Assimp reads the original compressed binary DirectX X and animated 3DS files.
Animations retain the original frame numbers and hierarchy; node transforms
are sampled once per source frame, not replaced with invented motion.
"""
import argparse
import hashlib
import json
import struct
import wave
from pathlib import Path

import assimp_py as assimp
import miniaudio
import numpy as np
from PIL import Image


def lerp_keys(times, values, time, default):
    times, values = np.asarray(times), np.asarray(values)
    if not len(times):
        return np.array(default, dtype=np.float64)
    values = values.reshape(len(times), -1)
    index = max(0, min(int(np.searchsorted(times, time, side="right"))-1, len(times)-1))
    if index == len(times)-1 or time <= times[0]:
        return values[index].copy()
    fraction = (time-times[index])/(times[index+1]-times[index])
    a, b = values[index], values[index+1]
    if len(a) == 4:  # Assimp quaternion order: w, x, y, z.
        if np.dot(a, b) < 0:
            b = -b
        cosine = np.clip(np.dot(a, b), -1, 1)
        if cosine < 0.9995:
            angle = np.arccos(cosine)
            return (np.sin((1-fraction)*angle)*a+np.sin(fraction*angle)*b)/np.sin(angle)
        v = a+(b-a)*fraction
        return v/np.linalg.norm(v)
    return a+(b-a)*fraction


def node_transform(node, channel, frame):
    if channel is None:
        return np.asarray(node.transformation, dtype=np.float64)
    position = lerp_keys(channel.position_key_times, channel.position_key_values, frame, [0,0,0])
    scale = lerp_keys(channel.scaling_key_times, channel.scaling_key_values, frame, [1,1,1])
    w,x,y,z = lerp_keys(channel.rotation_key_times, channel.rotation_key_values, frame, [1,0,0,0])
    matrix = np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w),position[0]],
                       [2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w),position[1]],
                       [2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y),position[2]],
                       [0,0,0,1]], dtype=np.float64)
    matrix[:3,:3] *= scale
    return matrix


def convert_mesh(source, target, game, files):
    flags = (assimp.Process_Triangulate | assimp.Process_MakeLeftHanded |
             assimp.Process_FlipWindingOrder | assimp.Process_FlipUVs |
             assimp.Process_GenSmoothNormals)
    scene = assimp.import_file(str(source), flags)
    animation = scene.animations[0] if scene.num_animations else None
    channels = {c.node_name:c for c in animation.channels} if animation else {}
    frames = int(animation.duration)+1 if animation else 1
    if not 1 <= frames <= 10001:
        raise ValueError(f"Invalid animation duration in {source}")
    nodes = []

    def walk(node, parent=-1):
        index = len(nodes)
        nodes.append((node, parent))
        for child in node.children:
            walk(child, index)
    walk(scene.root_node)
    instances = [(index, mesh) for index,(node,_) in enumerate(nodes) for mesh in node.mesh_indices]
    matrices = [[] for _ in instances]
    for frame in range(frames):
        world = []
        for node,parent in nodes:
            transform = node_transform(node, channels.get(node.name), frame)
            world.append(world[parent]@transform if parent >= 0 else transform)
        for index,(node_index,_) in enumerate(instances):
            matrices[index].append(world[node_index])
    target.parent.mkdir(parents=True, exist_ok=True)
    triangle_count = 0
    bounds_min, bounds_max = np.full(3, np.inf), np.full(3, -np.inf)
    with target.open("wb") as out:
        out.write(b"TITOMSH1")
        out.write(struct.pack("<I",len(instances)))
        for instance,(_,mesh_index) in enumerate(instances):
            mesh = scene.meshes[mesh_index]
            material = scene.materials[mesh.material_index]
            vertices = np.asarray(mesh.vertices).reshape(-1,3)
            normals = np.asarray(mesh.normals).reshape(-1,3) if mesh.normals else np.zeros_like(vertices)
            uv = np.asarray(mesh.texcoords[0]).reshape(len(vertices),-1)[:,:2] if mesh.texcoords else np.zeros((len(vertices),2))
            indices = np.asarray(mesh.indices).reshape(-1,3)
            texture = material.get("TEXTURE_BASE","").replace("\\","/").split("/")[-1].lower()
            requested = (source.parent/texture).relative_to(game).as_posix().lower()
            match = files.get(requested)
            if match is None:
                match = next((p for k,p in files.items() if k.endswith('/'+texture)), None)
            # Cart textures are explicitly assigned by the original program;
            # the 3DS material still names the author's old DOS filename.
            texture = match.relative_to(game).as_posix().lower()+".bmp" if match else ""
            encoded = texture.encode("utf-8")
            color = list(material.get("COLOR_DIFFUSE",[1,1,1,1]))
            color = (color+[1])[:4]
            color[3] = material.get("OPACITY",color[3])
            out.write(struct.pack("<IIII4f",len(vertices),len(indices),frames,len(encoded),*color))
            out.write(encoded)
            out.write(np.column_stack([vertices,normals,uv]).astype('<f4').tobytes())
            out.write(indices.astype('<u4').tobytes())
            out.write(np.asarray(matrices[instance],dtype='<f4').tobytes())
            xyz = (matrices[instance][0]@np.column_stack([vertices,np.ones(len(vertices))]).T).T[:,:3]
            bounds_min = np.minimum(bounds_min,xyz.min(axis=0))
            bounds_max = np.maximum(bounds_max,xyz.max(axis=0))
            triangle_count += len(indices)
    return dict(meshes=len(instances),triangles=triangle_count,frames=frames,
                bounds=[bounds_min.tolist(),bounds_max.tolist()])


def convert(game, output):
    game,output = game.resolve(),output.resolve()
    files = {p.relative_to(game).as_posix().lower():p for p in game.rglob('*') if p.is_file()}
    manifest = {"format":1,"assets":{}}
    for relative,source in sorted(files.items()):
        suffix = source.suffix.lower()
        if suffix in ('.3ds','.x'):
            target = output/(relative+'.tmsh')
            info = convert_mesh(source,target,game,files)
        elif suffix in ('.bmp','.jpg','.gif'):
            target = output/(relative+'.bmp')
            target.parent.mkdir(parents=True,exist_ok=True)
            with Image.open(source) as image:
                image.convert('RGB').save(target,format='BMP')
            info = {"image":True}
        elif suffix in ('.mp3','.wav'):
            target = output/(relative+'.wav')
            target.parent.mkdir(parents=True,exist_ok=True)
            pcm = miniaudio.decode_file(str(source),output_format=miniaudio.SampleFormat.SIGNED16,
                                        nchannels=2,sample_rate=48000)
            with wave.open(str(target),'wb') as out:
                out.setnchannels(2)
                out.setsampwidth(2)
                out.setframerate(48000)
                out.writeframes(pcm.samples.tobytes())
            info = {"audio_frames":pcm.num_frames}
        elif relative in ('screen_selection/data.txt','screen_selection/end_data.txt'):
            target = output/relative
            target.parent.mkdir(parents=True,exist_ok=True)
            target.write_bytes(source.read_bytes())
            info = {"initial_save":True}
        else:
            continue
        info.update(sha256=hashlib.sha256(source.read_bytes()).hexdigest(),output=target.relative_to(output).as_posix())
        manifest['assets'][relative] = info
        print(f"{relative}: {info.get('triangles','media')}")
    (output/'manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
    return manifest


if __name__ == '__main__':
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--game',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    args = ap.parse_args()
    convert(args.game,args.output)
