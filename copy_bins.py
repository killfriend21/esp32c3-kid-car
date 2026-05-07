Import("env")
import shutil, os, struct
from datetime import datetime

def copy_bins(source, target, env):
    build_dir   = env.subst("$BUILD_DIR")
    project_dir = env.subst("$PROJECT_DIR")

    fw_src = os.path.join(build_dir,   "firmware.bin")
    fs_src = os.path.join(build_dir,   "littlefs.bin")
    fw_dst = os.path.join(project_dir, "firmware.bin")
    fs_dst = os.path.join(project_dir, "littlefs.bin")

    if os.path.exists(fw_src): shutil.copy(fw_src, fw_dst)
    if os.path.exists(fs_src): shutil.copy(fs_src, fs_dst)

    if os.path.exists(fw_dst) and os.path.exists(fs_dst):
        date_str = datetime.now().strftime("%Y%m%d")
        dst_pkg  = os.path.join(project_dir, f"update_{date_str}.bin")

        fw_data = open(fw_dst, "rb").read()
        fs_data = open(fs_dst, "rb").read()

        with open(dst_pkg, "wb") as f:
            f.write(b"WTRF")
            f.write(struct.pack("<I", len(fw_data)))
            f.write(fw_data)
            f.write(struct.pack("<I", len(fs_data)))
            f.write(fs_data)

        print(f"Created {os.path.basename(dst_pkg)} ({os.path.getsize(dst_pkg)} bytes)")

        os.remove(fw_dst)
        os.remove(fs_dst)
        print("Removed firmware.bin and littlefs.bin")

env.AddPostAction("$BUILD_DIR/firmware.bin",  copy_bins)
env.AddPostAction("$BUILD_DIR/littlefs.bin",   copy_bins)
