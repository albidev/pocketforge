import json
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path
from pocketforge import catalog, metadata
from pocketforge.cli import main
FIX=Path(__file__).resolve().parent/"fixtures"/"metadata"
CAT=Path(__file__).resolve().parent/"fixtures"/"catalog"/"golden.pfc"
class MetadataProviderTests(unittest.TestCase):
 def test_valid_and_fresh(self):
  for n in ("valid_minimal.json","valid_full.json"): self.assertTrue(metadata.validate_provider_bytes((FIX/n).read_bytes())["valid"])
  self.assertEqual(subprocess.run([sys.executable,str(FIX/"generate.py"),"--check"]).returncode,0)
 def test_strict_json(self):
  for data,code in [(b'{"format_version":1,"format_version":1}',"KEY_DUPLICATE"),(b'{"x":NaN}',"PROVIDER_JSON_INVALID"),(b'{"x":Infinity}',"PROVIDER_JSON_INVALID"),(b'{"x":"\\ud800"}',"PROVIDER_JSON_INVALID"),(b"\xff","PROVIDER_JSON_INVALID"),(b"{","PROVIDER_JSON_INVALID"),(b"{}","PROVIDER_SCHEMA_INVALID")]:
   self.assertEqual(metadata.validate_provider_bytes(data)["errors"][0]["code"],code)
 def test_required_provenance_vocabulary_schema_and_limits(self):
  base=json.loads((FIX/"valid_minimal.json").read_text())
  cases=[(lambda x:x.pop("provenance"),"PROVENANCE_MISSING"),(lambda x:x.update(extra=1),"PROVIDER_SCHEMA_INVALID"),(lambda x:x["provenance"].pop("license"),"PROVENANCE_MISSING"),(lambda x:x["provenance"].update(date="2026-02-31"),"PROVIDER_SCHEMA_INVALID"),(lambda x:x.update(entries=[{"system":"nes","rom_name":"x","languages":[{"value":"xx","confidence":"declared"}]}]),"VOCABULARY_UNKNOWN"),(lambda x:x.update(entries=[{"mame_short_name":"x","regions":[{"value":"USA","confidence":"guess"}]}]),"VOCABULARY_UNKNOWN"),(lambda x:x.update(entries=[{"system":"nes","rom_name":"x","bad":1}]),"PROVIDER_SCHEMA_INVALID"),(lambda x:x.update(entries=[{"system":"nes","rom_name":"x"}]*2),"KEY_DUPLICATE"),(lambda x:x.update(entries=[{"system":"nes","rom_name":"x","regions":[{"value":"USA","confidence":"declared"},{"value":"USA","confidence":"declared"}]}]),"KEY_DUPLICATE")]
  for mutate,code in cases:
   v=json.loads(json.dumps(base));mutate(v);self.assertEqual(metadata.validate_provider_bytes(json.dumps(v).encode())["errors"][0]["code"],code)
  self.assertEqual(metadata.validate_provider_bytes(b" "*(metadata.MAX_PROVIDER_BYTES+1))["errors"][0]["code"],"LIMIT_EXCEEDED")
  exact=json.loads(json.dumps(base));exact["provenance"]["provider_name"]="x"*metadata.MAX_STRING_BYTES
  raw=json.dumps(exact).encode();self.assertTrue(metadata.validate_provider_bytes(raw)["valid"])
  self.assertEqual(metadata.validate_provider_bytes(json.dumps({**exact,"provenance":{**exact["provenance"],"provider_name":"x"*(metadata.MAX_STRING_BYTES+1)}}).encode())["errors"][0]["code"],"LIMIT_EXCEEDED")
  listing=json.loads(json.dumps(base));codes=sorted(metadata.LANGUAGES);listing["entries"]=[{"system":"nes","rom_name":"list.nes","languages":[{"value":code,"confidence":"declared"} for code in codes[:metadata.MAX_LIST_ITEMS]]}]
  self.assertTrue(metadata.validate_provider_bytes(json.dumps(listing).encode())["valid"])
  listing["entries"][0]["languages"].append({"value":codes[metadata.MAX_LIST_ITEMS],"confidence":"declared"})
  self.assertEqual(metadata.validate_provider_bytes(json.dumps(listing).encode())["errors"][0]["code"],"LIMIT_EXCEEDED")
  self.assertTrue(metadata.validate_provider_bytes(b" "*(metadata.MAX_PROVIDER_BYTES-len((FIX/"valid_minimal.json").read_bytes()))+(FIX/"valid_minimal.json").read_bytes())["valid"])
  v=json.loads(json.dumps(base));v["entries"]=[{"system":"nes","rom_name":str(i)} for i in range(metadata.MAX_ENTRIES)];self.assertTrue(metadata.validate_provider_bytes(json.dumps(v).encode())["valid"])
  v["entries"].append({"system":"nes","rom_name":"overflow"});self.assertEqual(metadata.validate_provider_bytes(json.dumps(v).encode())["errors"][0]["code"],"LIMIT_EXCEEDED")
  v=json.loads(json.dumps(base));v["provenance"]["provider_name"]="é"*(metadata.MAX_STRING_BYTES//2+1);self.assertEqual(metadata.validate_provider_bytes(json.dumps(v,ensure_ascii=False).encode())["errors"][0]["code"],"LIMIT_EXCEEDED")
 def test_parent_warnings(self):
  v=json.loads((FIX/"valid_full.json").read_text());v["entries"][0]["parent_short_name"]="missing";v["entries"][1]["parent_short_name"]="pxrun";r=metadata.validate_provider_bytes(json.dumps(v).encode());self.assertIn("PARENT_DANGLING",[x["code"] for x in r["warnings"]]);v["entries"][0]["parent_short_name"]="pxbase";self.assertIn("PARENT_CYCLE",[x["code"] for x in metadata.validate_provider_bytes(json.dumps(v).encode())["warnings"]])
 def test_build_keeps_all_and_rank_two_unknown(self):
  with tempfile.TemporaryDirectory() as td:
   out=str(Path(td)/"out.json");r=metadata.build_sidecar(str(CAT),"main",[],out);g=catalog.read_catalog(CAT.read_bytes());s=json.loads(Path(out).read_text());self.assertEqual(r["games"],len(g));self.assertEqual(len(s["games"]),len(g));self.assertEqual(len({x["game_id"] for x in s["games"]}),len(g));self.assertEqual([x["game_id"] for x in s["games"]],sorted(x["game_id"] for x in s["games"]));byid={x["game_id"]:x for x in s["games"]}
   for game in g:
    if game["english_rank"]==2:self.assertEqual(byid[metadata.storage.game_id("main",catalog.SYSTEM_IDS.index(game["system"]),game["path"])]["metadata"]["languages"][0]["value"],"unknown")
   large=Path(td);large_catalog=large/"larger.pfc";large_catalog.write_bytes(catalog.compile_catalog([{"system":"nes","title":f"Pixel Run {i:03d}","path":f"FC/pixel-{i:03d}.nes"} for i in range(100)]));large_out=large/"larger-metadata.json";large_result=metadata.build_sidecar(str(large_catalog),"main",[],str(large_out));self.assertEqual(large_result["games"],100);self.assertEqual(len(json.loads(large_out.read_text())["games"]),100)
 def test_conflict_precedence_and_stability(self):
  with tempfile.TemporaryDirectory() as td:
   td=Path(td);ps=[]
   for i,lang in enumerate(("en","fr")):
    v=json.loads((FIX/"valid_full.json").read_text());v["provenance"]["provider_name"]=f"Provider {i}";v["entries"]=[{"system":"nes","rom_path":"roms/FC/Brick Lane.nes","regions":[{"value":"USA","confidence":"declared"},{"value":"Europe","confidence":"declared"}],"languages":[{"value":lang,"confidence":"declared"}]}];p=td/f"p{i}.json";p.write_text(json.dumps(v));ps.append(str(p))
   a,b=str(td/"a.json"),str(td/"b.json");r=metadata.build_sidecar(str(CAT),"main",ps,a);metadata.build_sidecar(str(CAT),"main",ps,b);self.assertEqual(Path(a).read_bytes(),Path(b).read_bytes());self.assertTrue(r["conflicts"]);self.assertEqual(r["conflicts"][0]["kept"][0]["value"],"en");g=next(x for x in json.loads(Path(a).read_text())["games"] if x["title"]=="Brick Lane");self.assertEqual(g["metadata"]["languages"][0]["value"],"en");self.assertEqual(len(g["metadata"]["languages"]),1);self.assertEqual([x["value"] for x in g["metadata"]["regions"]],["Europe","USA"])
 def test_build_records_mame_clone_provenance(self):
  with tempfile.TemporaryDirectory() as td:
   td=Path(td);cat=td/"arcade.pfc";cat.write_bytes(catalog.compile_catalog([{"system":"arcade","title":"pxrun","path":"MAME/pxrun.zip"}]));out=td/"arcade.json";provider=FIX/"valid_full.json";metadata.build_sidecar(str(cat),"main",[str(provider)],str(out));game=json.loads(out.read_text())["games"][0]["metadata"];self.assertEqual(game["mame_short_name"]["value"],"pxrun");self.assertEqual(game["mame_short_name"]["provenance"]["source"],"Synthetic Gazetteer");self.assertEqual(game["parent_short_name"]["value"],"pxbase");self.assertEqual(game["parent_short_name"]["confidence"],"declared")
   later=json.loads((FIX/"valid_minimal.json").read_text());later["provenance"]["provider_name"]="Later Gazetteer";later["entries"]=[{"mame_short_name":"pxrun","parent_short_name":"pxother"}];later_path=td/"later.json";later_path.write_text(json.dumps(later));metadata.build_sidecar(str(cat),"main",[str(provider),str(later_path)],str(out));result=json.loads(out.read_text());self.assertEqual(result["games"][0]["metadata"]["parent_short_name"]["value"],"pxbase");conflict=next(x for x in result["conflicts"] if x["field"]=="parent_short_name");self.assertEqual(conflict["kept"]["provenance"]["source"],"Synthetic Gazetteer");self.assertEqual(conflict["rejected"]["provenance"]["source"],"Later Gazetteer")
 def test_provider_order_without_conflicts_is_byte_stable(self):
  with tempfile.TemporaryDirectory() as td:
   td=Path(td);ps=[]
   for i,(system,path,lang) in enumerate((("nes","roms/FC/Brick Lane.nes","en"),("gba","GBA/Gamma Orchard.gba","fr"))):
    value=json.loads((FIX/"valid_minimal.json").read_text());value["provenance"]["provider_name"]=f"Provider {i}";value["entries"]=[{"system":system,"rom_path":path,"languages":[{"value":lang,"confidence":"declared"}]}]
    if i == 1:value["entries"].append({"system":"nes","rom_path":"roms/FC/Brick Lane.nes","languages":[{"value":"en","confidence":"declared"}]})
    p=td/f"p{i}.json";p.write_text(json.dumps(value));ps.append(str(p))
   a,b=str(td/"first.json"),str(td/"reverse.json");metadata.build_sidecar(str(CAT),"main",ps,a);metadata.build_sidecar(str(CAT),"main",list(reversed(ps)),b);self.assertEqual(Path(a).read_bytes(),Path(b).read_bytes())
 def test_output_refusals_do_not_change_inputs(self):
  with tempfile.TemporaryDirectory() as td:
   p=str(FIX/"valid_minimal.json");before=(CAT.read_bytes(),Path(p).read_bytes());link=str(Path(td)/"link");Path(link).symlink_to(Path(td)/"target");alias=Path(td)/"catalog-alias";alias.symlink_to(CAT.parent,target_is_directory=True)
   for out in ("",str(CAT),p,link,str(Path(td)/"absent/out"),str(alias/CAT.name)):
    with self.assertRaises(metadata.MetadataError) as e:metadata.build_sidecar(str(CAT),"main",[p],out)
    self.assertEqual(e.exception.code,"OUTPUT_INVALID")
   self.assertEqual(before,(CAT.read_bytes(),Path(p).read_bytes()))
 def test_cli_json_reports_stable_error_codes(self):
  import io
  from contextlib import redirect_stdout
  with tempfile.TemporaryDirectory() as td:
   td=Path(td);base=json.loads((FIX/"valid_minimal.json").read_text());cases=[]
   cases.append(("json",b"{", "PROVIDER_JSON_INVALID"))
   bad=json.loads(json.dumps(base));bad.pop("provenance");cases.append(("provenance",json.dumps(bad).encode(),"PROVENANCE_MISSING"))
   bad=json.loads(json.dumps(base));bad["entries"]=[{"system":"nes","rom_name":"x","languages":[{"value":"xx","confidence":"declared"}]}];cases.append(("vocab",json.dumps(bad).encode(),"VOCABULARY_UNKNOWN"))
   bad=json.loads(json.dumps(base));bad["entries"]=[{"system":"nes","rom_name":"x"}]*2;cases.append(("duplicate",json.dumps(bad).encode(),"KEY_DUPLICATE"))
   bad=json.loads(json.dumps(base));bad["unknown"]=1;cases.append(("schema",json.dumps(bad).encode(),"PROVIDER_SCHEMA_INVALID"))
   cases.append(("limit",b" "*(metadata.MAX_PROVIDER_BYTES+1),"LIMIT_EXCEEDED"))
   for name,data,expected in cases:
    path=td/f"{name}.json";path.write_bytes(data);out=io.StringIO()
    with redirect_stdout(out):code=main(["metadata","check",str(path)])
    result=json.loads(out.getvalue());self.assertEqual(code,1);self.assertEqual(result["errors"][0]["code"],expected)
   malformed=td/"bad-provider.json";malformed.write_bytes(b"{");output=td/"sidecar.json";out=io.StringIO()
   with redirect_stdout(out):code=main(["metadata","build","--catalog",str(CAT),"--provider",str(malformed),"--output",str(output)])
   self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"],"PROVIDER_JSON_INVALID")
   out=io.StringIO()
   with redirect_stdout(out):code=main(["metadata","check",str(td/"missing-provider.json")])
   self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"],"IO_ERROR")
   out=io.StringIO()
   with redirect_stdout(out):code=main(["metadata","build","--catalog",str(CAT),"--output",""])
   self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"],"OUTPUT_INVALID")
   invalid_catalog=td/"invalid.pfc";invalid_catalog.write_bytes(b"bad");out=io.StringIO()
   with redirect_stdout(out):code=main(["metadata","build","--catalog",str(invalid_catalog),"--output",str(output)])
   self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"],"CATALOG_INVALID")
   out=io.StringIO()
   with redirect_stdout(out):code=main(["metadata","build","--catalog",str(td/"missing.pfc"),"--output",str(output)])
   self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["errors"][0]["code"],"IO_ERROR")
  out=io.StringIO()
  with redirect_stdout(out):code=main(["metadata","check"])
  self.assertEqual(code,2);self.assertEqual(json.loads(out.getvalue())["code"],"USAGE_INVALID")
 def test_cli_json(self):
  import io
  from contextlib import redirect_stdout
  with tempfile.TemporaryDirectory() as td:
   output=str(Path(td)/"built.json");out=io.StringIO()
   with redirect_stdout(out):self.assertEqual(main(["metadata","build","--catalog",str(CAT),"--root-id","main","--output",output]),0)
   result=json.loads(out.getvalue());self.assertTrue(result["valid"]);self.assertEqual(result["games"],len(catalog.read_catalog(CAT.read_bytes())))
  for args,code in [(["metadata","check",str(FIX/"valid_minimal.json")],0),(["metadata","check",str(FIX/"valid_full.json")],0),(["metadata","check",str(FIX/"bad.json")],2),(["metadata","build","--catalog",str(CAT),"--root-id","main","--output",""],2),(["metadata","check"],2)]:
   out=io.StringIO()
   with redirect_stdout(out):self.assertEqual(main(args),code)
   self.assertIsInstance(json.loads(out.getvalue()),dict)
if __name__=="__main__":unittest.main()
