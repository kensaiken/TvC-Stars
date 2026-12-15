"""Input folders (set by build.py): EU / JP = the discs' files/fpack/, SEQ = scratch folder with Ken's scripts."""
import os
EU=os.environ['HAK_EU'].replace('\\','/').rstrip('/')+'/'
JP=os.environ['HAK_JP'].replace('\\','/').rstrip('/')+'/'
SEQ=os.environ['HAK_SEQ'].replace('\\','/').rstrip('/')+'/'
HERE=os.path.dirname(os.path.abspath(__file__)).replace('\\','/')+'/'
