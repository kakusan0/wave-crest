SK = "ToolsetRegistry.AgentSkillToolset."
P = "/Game/CruiseShip/Skills/CruiseShipConventions.CruiseShipConventions_C"
ADD = """
## 内装（C++ の ARoomBuilder）
- 部屋は 部屋の種類（DA_RoomType）× テーマ（DA_Theme）× シード で ARoomBuilder が組み立てる。1部屋ずつ手で作り込まない。増やすときはデータ（部屋の種類・家具セット・テーマ）を足す
- 部品は 1m 格子・天井高 3m・原点は角。壁は部屋の外側（厚さ 10cm）に立ち、室内側が +Y。家具は原点が底面の中心、正面が +Y、背面が壁側。Blender（x, y, z）m は Unreal（x, -y, z）×100
- マテリアルスロット名（Int_Floor・Int_Wall・Int_WallAccent・Int_Ceiling・Int_Trim・Int_Wood・Int_Fabric・Int_Stone・Int_Accent・Int_Glass・Int_Light・Int_Plant・Int_Linen・Int_Deck）でテーマの MI を差し替える。新しい部品も同じスロット名を使う
- 親マテリアルは M_Interior（模様のテクスチャ × 2色）と M_InteriorGlass だけ。模様は Blender のノードを 4D トーラス上でサンプリングして継ぎ目なく焼く（build_interior.py）
- 部品と照明はカメラから 60m 先で描かない（CullDistance）。遠景のスクリーンショットで部屋が消えるのは不具合ではない
"""
def run():
    cur = call(SK + "GetSkills", SkillPaths=[P])["returnValue"][P]
    ins = cur["instructions"]
    ins = ins.replace("C++ は Source/MyProject の航路計画と自動操船だけ", "C++ は Source/MyProject の航路計画・自動操船・内装の組み立てだけ")
    if "## 内装（C++ の ARoomBuilder）" not in ins:
        ins = ins.rstrip("\n") + "\n" + ADD
    desc = call(SK + "ListSkills")["returnValue"][P]
    r = call(SK + "UpdateSkill", SkillPath=P, Description=desc, Details={"Instructions": ins})["returnValue"]
    return {"r": r, "len": len(ins)}
