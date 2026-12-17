#!/usr/bin/env python3
"""Build a deterministic, bounded offline count model from a licensed Tatoeba export.
No network access; original archives and attribution metadata are supplied explicitly.
The split uses normalized whole sentences, never token-level random splits.
"""
import argparse,bz2,collections,hashlib,json,re,unicodedata
from pathlib import Path
WORD=re.compile(r"[^\W\d_]+(?:[-'’][^\W\d_]+)*",re.UNICODE)
BOUNDARY=re.compile(r'[.!?;:\n]')
LIMITS={1:40000,2:80000,3:60000,4:30000,5:15000}
def normalize(s):return unicodedata.normalize('NFC',s).casefold()
def segments(s):
 for segment in BOUNDARY.split(unicodedata.normalize('NFC',s)):
  tokens=[normalize(m.group()) for m in WORD.finditer(segment)]
  if tokens and all(len(t)<=64 for t in tokens):yield tokens

def main():
 p=argparse.ArgumentParser(description=__doc__);p.add_argument('--sentences',type=Path,required=True);p.add_argument('--credits',type=Path,required=True);p.add_argument('--output',type=Path,required=True);p.add_argument('--evaluation',type=Path,required=True);a=p.parse_args()
 a.output.mkdir(parents=True,exist_ok=True);a.evaluation.mkdir(parents=True,exist_ok=True)
 train=[];held=[];seen=set();segment_seen=set();ids=[]
 with bz2.open(a.sentences,'rt',encoding='utf-8') as f:
  for row in f:
   fields=row.rstrip('\n').split('\t')
   if len(fields)<3 or fields[1]!='por':continue
   text=fields[2];normalized=' '.join(normalize(text).split())
   if normalized in seen or len(text)>1000:continue
   seen.add(normalized);ids.append(fields[0])
   for tokens in segments(text):
    # Punctuation/spacing variants and identical clauses share one split.
    segment=' '.join(tokens)
    if segment in segment_seen:continue
    segment_seen.add(segment)
    target=held if int(hashlib.sha256(segment.encode()).hexdigest()[:8],16)%20==0 else train
    target.append(tokens)
 # Retain credits for all selected source sentences; no user projects are read.
 authors=set()
 with bz2.open(a.credits,'rt',encoding='utf-8') as f:
  for row in f:
   fields=row.rstrip('\n').split('\t')
   if len(fields)>=4 and fields[1]=='por':authors.add(fields[3])
 (a.output/'CONTRIBUTORS.txt').write_text('\n'.join(sorted(authors))+'\n',encoding='utf-8')
 counts_by_order={};model=a.output/'pt-context-v1.lm'
 with model.open('w',encoding='utf-8',newline='\n') as out:
  out.write('# INDE count model 1; Tatoeba Portuguese; CC BY 2.0 FR\n')
  for order,limit in LIMITS.items():
   counts=collections.Counter()
   for sentence in train:
    tokens=sentence+['</s>']
    for i in range(len(tokens)-order+1):counts[tuple(tokens[i:i+order])]+=1
   minimum=2 if order<=3 else 3
   # Limit each conditional distribution while keeping frequent long contexts.
   rows=[];per_context=collections.Counter()
   for tokens,count in sorted(counts.items(),key=lambda pair:(-pair[1],pair[0])):
    if count<minimum:break
    context=tokens[:-1]
    if order>1 and per_context[context]>=16:continue
    per_context[context]+=1;rows.append((tokens,count))
    if len(rows)>=limit:break
   counts_by_order[order]=len(rows)
   out.write(f'\\{order}-grams:\n')
   for tokens,count in sorted(rows):out.write(f'{count} '+ ' '.join(tokens)+'\n')
  out.write('\\end\\\n')
 # Separate exact text hashes avoid identical normalized sentences in both folds.
 # Target coverage includes every eligible token, not only in-vocabulary words.
 cases=[]
 for tokens in held:
  for i in range(1,len(tokens)):
   before=' '.join(tokens[max(0,i-8):i])+' '
   phrase=' '.join(tokens[i:i+2]) if i+1<len(tokens) else ''
   cases.append((before,tokens[i],phrase))
 # Fixed spread over the full held-out collection, not its first authors only.
 sample=sorted(cases,key=lambda v:hashlib.sha256('\t'.join(v).encode()).digest())[:20000]
 (a.evaluation/'heldout.tsv').write_text(''.join('\t'.join(v)+'\n' for v in sample),encoding='utf-8')
 sha=lambda path:hashlib.sha256(path.read_bytes()).hexdigest()
 manifest={'format':'inde-count-model-v1','language':'por','variety':'Portuguese, mixed variants; not an exclusive pt-BR corpus','source':'Tatoeba Portuguese weekly export','source_url':'https://downloads.tatoeba.org/exports/per_language/por/por_sentences.tsv.bz2','credits_url':'https://downloads.tatoeba.org/exports/per_language/por/por_sentences_detailed.tsv.bz2','snapshot_date':'2026-12-12','license':'CC BY 2.0 FR','license_url':'https://creativecommons.org/licenses/by/2.0/fr/','source_sha256':sha(a.sentences),'credits_sha256':sha(a.credits),'model_sha256':sha(model),'model_bytes':model.stat().st_size,'unique_source_sentences':len(seen),'unique_tokenized_segments':len(segment_seen),'train_segments':len(train),'heldout_segments':len(held),'train_tokens':sum(map(len,train)),'evaluation_cases':len(sample),'evaluation_sha256':sha(a.evaluation/'heldout.tsv'),'ngrams':counts_by_order,'maximum_order':5,'pruning':{'order_1_to_3_min':2,'order_4_to_5_min':3,'max_successors_per_context':16,'order_limits':LIMITS},'split':'SHA256(NFC+casefold tokenized whole punctuation-bounded segment) % 20 == 0 held out; remaining 95% training; exact token sequences deduplicated before splitting','transformations':['deduplicate normalized sentences and tokenized segments (including punctuation variants)','split at sentence and clause punctuation','Unicode letter tokens with internal apostrophes or hyphens','drop numbers and other symbols','NFC and casefold','count up to five-grams','add end-of-segment marker','prune rare sequences and cap conditional alternatives'],'authors_file':'CONTRIBUTORS.txt','evaluation_limitations':['mixed Portuguese variants','many translation variants and recurring names; near-duplicates may remain across folds','sentence collection, not representative of all literary prose','no user manuscript used']}
 (a.output/'manifest.json').write_text(json.dumps(manifest,ensure_ascii=False,indent=2)+'\n');print(json.dumps(manifest,ensure_ascii=False),flush=True)
if __name__=='__main__':main()
