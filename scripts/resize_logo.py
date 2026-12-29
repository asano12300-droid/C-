from pathlib import Path
import sys
from PIL import Image

def resize_to_icon(
    input_path: str = "ryu.png",
    output_path: str = "logo.pne",
    size: int = 64,
) -> None:
    src = Path(input_path)
    if not src.exists():
        print(f"エラー: {src}が見つかりません。")
        sys.exit(1)

    with Image.open(src) as img:
        # 透過を保持したまま RGBA に変換
        img = img.convert("RGBA")
        # アスペクト比を保って指定サイズ内に収める
        img.thumbnail((size, size), Image.Resampling.LANCZOS)

        # 正方形の透明なキャンパスを生成し、中央に配置
        canvas = Image.new("RGBA", (size, size), (0,0,0,0))
        offset_x = (size - img.width) // 2
        offset_y = (size - img.height) // 2
        canvas.paste(img, (offset_x, offset_y), img)

        canvas.save(output_path, "PNG")
        print(f"作成しました: {output_path} ({size}×{size} px)")

if __name__ == "__main__":
    target_size = int(sys.argv[1]) if len(sys.argv) > 1 else 64
    resize_to_icon("ryu.png", "logo.png", target_size)
